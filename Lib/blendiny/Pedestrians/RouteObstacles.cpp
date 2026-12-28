#include "RouteObstacles.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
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

PlanArea areaOf(const Bridges::Bridge& bridge, const Bridges::Footprint& footprint)
{
    auto cornerAt = [&](float across, float along)
    {
        auto [offset, station] = footprint.placeAt(along * 0.5f, across * 0.5f);
        return bridge.worldAt(offset, station);
    };

    return PlanArea {{cornerAt(-1.f, -1.f),
                      cornerAt(1.f, -1.f),
                      cornerAt(1.f, 1.f),
                      cornerAt(-1.f, 1.f)}};
}
} // namespace

PlanArea::PlanArea(World::Ring cornersToUse)
    : corners(std::move(cornersToUse))
    , bounds(Movement::PlanBounds::of(corners))
{
}

double PlanArea::distanceTo(Movement::PlanVector point) const
{
    if (Movement::isInside(corners, point.rounded()))
        return 0.0;

    auto nearest = std::numeric_limits<double>::infinity();
    auto previous = corners.back();

    for (auto corner: corners)
    {
        nearest = std::min(nearest, distanceToEdge(point, previous, corner));
        previous = corner;
    }

    return nearest;
}

double DeckStretch::topAt(Movement::PlanVector point) const
{
    auto along =
        (point.x - start.x) * direction.x + (point.z - start.z) * direction.z;
    return std::lerp(startTop, endTop, std::clamp(along / length, 0.0, 1.0));
}

RouteObstacles::RouteObstacles(const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
{
}

RouteObstacles::RouteObstacles(const eacp::Vector<Bridges::Bridge>& bridges,
                               const eacp::Vector<World::Ring>& walls,
                               const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
{
    for (auto& ring: walls)
        solids.add(PlanArea {ring});

    for (auto& bridge: bridges)
    {
        for (auto& footprint: bridge.footprints)
            solids.add(areaOf(bridge, footprint));

        for (auto& piece: bridge.pieces)
            for (auto& solid: piece.solids)
                if (auto* deck = std::get_if<Landmarks::Deck>(&solid.shape))
                    add(bridge, *deck);
    }
}

void RouteObstacles::add(const Bridges::Bridge& bridge, const Landmarks::Deck& deck)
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

        auto stretch = DeckStretch {.area = PlanArea {{sideOf(from, from.left),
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
bool RouteObstacles::canBeLow(const DeckStretch& deck) const
{
    constexpr auto steepestRise = 4.0;

    auto highestGround = -1000.f;

    for (auto corner: deck.area.corners)
        highestGround = std::max(highestGround, world->floorHeight(corner));

    return std::min(deck.startTop, deck.endTop) - deck.depth
           < highestGround + headroom + steepestRise;
}

std::optional<RouteObstacles>
    RouteObstacles::within(const Movement::PlanBounds& area, float margin) const
{
    auto found = RouteObstacles {*world};

    for (auto& solid: solids)
        if (boundsMeet(solid.bounds, area, margin))
            found.solids.add(solid);

    for (auto& deck: lowDecks)
        if (boundsMeet(deck.area.bounds, area, margin))
            found.lowDecks.add(deck);

    if (found.solids.empty() && found.lowDecks.empty())
        return {};

    for (auto& deck: decks)
        if (boundsMeet(deck.area.bounds, area, margin))
            found.decks.add(deck);

    return found;
}

bool RouteObstacles::isLowAt(const DeckStretch& deck,
                             Movement::PlanVector point) const
{
    constexpr auto nothingToTripOver = 0.02;

    auto ground = (double) world->floorHeight(point.rounded());
    auto top = deck.topAt(point);
    return top > ground + nothingToTripOver && top - deck.depth < ground + headroom;
}

bool RouteObstacles::isBlocked(Movement::PlanVector point, double clearance) const
{
    auto isNear = [&](const PlanArea& area)
    {
        return area.bounds.contains(point.rounded(), (float) clearance)
               && area.distanceTo(point) < clearance;
    };

    return std::ranges::any_of(solids, isNear)
           || std::ranges::any_of(
               lowDecks,
               [&](const DeckStretch& deck)
               { return isNear(deck.area) && isLowAt(deck, point); });
}

bool RouteObstacles::isAlongDeck(Movement::PlanVector point,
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
                   && deck.area.bounds.contains(point.rounded())
                   && deck.area.distanceTo(point) == 0.0;
        });
}
} // namespace blendiny::Pedestrians
