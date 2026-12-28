#include "BridgeObstacles.h"

#include <algorithm>
#include <cmath>
#include <variant>

namespace blendiny::Pedestrians
{
namespace
{
double distanceToEdge(Movement::PlanVector point, World::PointXZ a, World::PointXZ b)
{
    auto edgeX = (double) b.x - a.x;
    auto edgeZ = (double) b.z - a.z;
    auto x = point.x - a.x;
    auto z = point.z - a.z;
    auto squared = edgeX * edgeX + edgeZ * edgeZ;
    auto share = squared > 0.0
                     ? std::clamp((x * edgeX + z * edgeZ) / squared, 0.0, 1.0)
                     : 0.0;

    return std::hypot(x - edgeX * share, z - edgeZ * share);
}

bool boundsMeet(const Movement::PlanBounds& a,
                const Movement::PlanBounds& b,
                float margin)
{
    return a.lowest.x <= b.highest.x + margin && b.lowest.x <= a.highest.x + margin
           && a.lowest.z <= b.highest.z + margin
           && b.lowest.z <= a.highest.z + margin;
}

PlanQuad quadOf(const Bridges::Bridge& bridge, const Bridges::Footprint& footprint)
{
    auto cornerAt = [&](float across, float along)
    {
        return bridge.worldAt(footprint.offset + across * footprint.width * 0.5f,
                              footprint.station + along * footprint.length * 0.5f);
    };

    return PlanQuad {{cornerAt(-1.f, -1.f),
                      cornerAt(1.f, -1.f),
                      cornerAt(1.f, 1.f),
                      cornerAt(-1.f, 1.f)}};
}
} // namespace

PlanQuad::PlanQuad(const std::array<World::PointXZ, 4>& cornersToUse)
    : corners(cornersToUse)
    , bounds {corners[0], corners[0]}
{
    for (auto corner: corners)
        bounds = bounds.joinedWith({corner, corner});
}

double PlanQuad::distanceTo(Movement::PlanVector point) const
{
    auto nearest = distanceToEdge(point, corners[3], corners[0]);
    auto numLeft = 0;
    auto numRight = 0;

    for (auto index = 0; index < 4; ++index)
    {
        auto a = corners[index];
        auto b = corners[(index + 1) % 4];
        auto turn = ((double) b.x - a.x) * (point.z - a.z)
                    - ((double) b.z - a.z) * (point.x - a.x);

        numLeft += turn <= 0.0;
        numRight += turn >= 0.0;
        nearest = std::min(nearest, distanceToEdge(point, a, b));
    }

    auto isInside = numLeft == 4 || numRight == 4;
    return isInside ? 0.0 : nearest;
}

double DeckStretch::topAt(Movement::PlanVector point) const
{
    auto along =
        (point.x - start.x) * direction.x + (point.z - start.z) * direction.z;
    return std::lerp(startTop, endTop, std::clamp(along / length, 0.0, 1.0));
}

BridgeObstacles::BridgeObstacles(const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
{
}

BridgeObstacles::BridgeObstacles(const eacp::Vector<Bridges::Bridge>& bridges,
                                 const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
{
    for (auto& bridge: bridges)
    {
        for (auto& footprint: bridge.footprints)
            supports.add(quadOf(bridge, footprint));

        for (auto& piece: bridge.pieces)
            for (auto& solid: piece.solids)
                if (auto* deck = std::get_if<Landmarks::Deck>(&solid.shape))
                    add(bridge, *deck);
    }
}

void BridgeObstacles::add(const Bridges::Bridge& bridge, const Landmarks::Deck& deck)
{
    auto sideOf = [&](const Landmarks::Deck::Station& station, float metres)
    {
        return bridge.frame.toWorld(
            {station.at.x + metres * std::cos(station.heading),
             station.at.z + metres * std::sin(station.heading)});
    };

    for (auto index = 1; index < deck.path.size(); ++index)
    {
        auto& from = deck.path[index - 1];
        auto& to = deck.path[index];
        auto start = sideOf(from, 0.f);
        auto end = sideOf(to, 0.f);
        auto x = (double) end.x - start.x;
        auto z = (double) end.z - start.z;
        auto length = std::hypot(x, z);

        if (length == 0.0)
            continue;

        auto stretch = DeckStretch {.quad = PlanQuad {{sideOf(from, from.left),
                                                       sideOf(from, from.right),
                                                       sideOf(to, to.right),
                                                       sideOf(to, to.left)}},
                                    .start = {start.x, start.z},
                                    .direction = {x / length, z / length},
                                    .length = length,
                                    .startTop = from.at.y,
                                    .endTop = to.at.y,
                                    .depth = deck.depth};
        decks.add(stretch);

        if (canBeLow(stretch))
            lowDecks.add(stretch);
    }
}

// The ground may rise between the corners, but not by much.
bool BridgeObstacles::canBeLow(const DeckStretch& deck) const
{
    constexpr auto steepestRise = 4.0;

    auto highestGround = -1000.f;

    for (auto corner: deck.quad.corners)
        highestGround = std::max(highestGround, world->floorHeight(corner));

    return std::min(deck.startTop, deck.endTop) - deck.depth
           < highestGround + headroom + steepestRise;
}

std::optional<BridgeObstacles>
    BridgeObstacles::within(const Movement::PlanBounds& area, float margin) const
{
    auto found = BridgeObstacles {*world};

    for (auto& support: supports)
        if (boundsMeet(support.bounds, area, margin))
            found.supports.add(support);

    for (auto& deck: lowDecks)
        if (boundsMeet(deck.quad.bounds, area, margin))
            found.lowDecks.add(deck);

    if (found.supports.empty() && found.lowDecks.empty())
        return {};

    for (auto& deck: decks)
        if (boundsMeet(deck.quad.bounds, area, margin))
            found.decks.add(deck);

    return found;
}

bool BridgeObstacles::isLowAt(const DeckStretch& deck,
                              Movement::PlanVector point) const
{
    constexpr auto nothingToTripOver = 0.02;

    auto ground = (double) world->floorHeight(point.rounded());
    auto top = deck.topAt(point);
    return top > ground + nothingToTripOver && top - deck.depth < ground + headroom;
}

bool BridgeObstacles::isBlocked(Movement::PlanVector point, double clearance) const
{
    auto isNear = [&](const PlanQuad& quad)
    {
        return quad.bounds.contains(point.rounded(), (float) clearance)
               && quad.distanceTo(point) < clearance;
    };

    return std::ranges::any_of(supports, isNear)
           || std::ranges::any_of(
               lowDecks,
               [&](const DeckStretch& deck)
               { return isNear(deck.quad) && isLowAt(deck, point); });
}

bool BridgeObstacles::isAlongDeck(Movement::PlanVector point,
                                  World::PointXZ direction) const
{
    constexpr auto cosineOfSameWay = 0.94;

    return std::ranges::any_of(
        decks,
        [&](const DeckStretch& deck)
        {
            auto cosine =
                direction.x * deck.direction.x + direction.z * deck.direction.z;
            return std::abs(cosine) > cosineOfSameWay
                   && deck.quad.bounds.contains(point.rounded())
                   && deck.quad.distanceTo(point) == 0.0;
        });
}
} // namespace blendiny::Pedestrians
