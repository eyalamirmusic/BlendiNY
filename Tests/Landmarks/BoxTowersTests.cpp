#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>

namespace BoxTowersTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::Tier;
using World::PointXZ;

struct Tower
{
    int bin;
    World::TileKey tile;
    int numBins;
    int fewestLevels;
    float roof;
    float furthestOutsideTheSurvey = 0.35f;
};

constexpr auto towers = std::array {Tower {1090180, {-8, -32}, 1, 6, 472.4f},
                                    Tower {1023728, {-6, -32}, 1, 14, 435.3f},
                                    Tower {1090825, {-2, -25}, 1, 9, 397.114f},
                                    Tower {1088817, {-2, -32}, 2, 11, 419.15f},
                                    Tower {1088961, {-12, -19}, 1, 7, 395.f},
                                    Tower {1088797, {-1, 9}, 1, 4, 328.64f},
                                    Tower {1090777, {-5, -30}, 1, 10, 320.f},
                                    Tower {1091590, {-13, -19}, 1, 9, 305.f},
                                    Tower {1090122, {-12, -20}, 1, 63, 314.3f},
                                    Tower {1088795, {-1, 10}, 1, 3, 297.72f},
                                    Tower {1090184, {-8, -32}, 1, 11, 290.26f},
                                    Tower {1089428, {0, 7}, 1, 5, 277.8f},
                                    Tower {1090832, {-1, 11}, 1, 3, 278.14f},
                                    Tower {1089411, {-13, -18}, 1, 11, 276.f},
                                    Tower {1036474, {0, -30}, 1, 6, 230.95f, 14.2f}};

const Landmarks::Landmark& landmarkOf(const Tower& tower)
{
    return *Landmarks::findLandmark(tower.bin);
}

const World::Terrain& ground()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

City::TileMeshes meshesOf(const World::Tile& tile)
{
    static const auto colours = City::BuildingColours::embedded();
    return City::meshesOf({tile, {}, {}}, ground(), colours);
}

float metresOutside(PointXZ point, const World::Ring& ring)
{
    if (Shapes::isInside(ring, point))
        return 0.f;

    auto nearest = std::numeric_limits<float>::max();

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto x = to.x - from.x;
        auto z = to.z - from.z;
        auto along = ((point.x - from.x) * x + (point.z - from.z) * z)
                     / std::max(x * x + z * z, 1e-6f);
        along = std::clamp(along, 0.f, 1.f);
        nearest = std::min(
            nearest,
            std::hypot(point.x - from.x - x * along, point.z - from.z - z * along));
    }

    return nearest;
}

// Finds a point over the lower tier's top that the upper tier's bottom covers too.
bool standsOn(const Tier& upper, const Tier& lower)
{
    constexpr auto spacing = 0.5f;
    auto& roof = lower.topOutline.empty() ? lower.outline : lower.topOutline;
    auto bounds = Movement::PlanBounds::of(upper.outline);

    for (auto x = bounds.lowest.x + 0.25f; x < bounds.highest.x; x += spacing)
        for (auto z = bounds.lowest.z + 0.25f; z < bounds.highest.z; z += spacing)
            if (Shapes::isInside(upper.outline, {x, z})
                && Shapes::isInside(roof, {x, z}))
                return true;

    return false;
}

// The building records that a building adds to its tile's walls, leaving out those
// of `tested`.
int numRecordsOf(const World::Building& building, const Landmarks::Landmark& tested)
{
    auto* landmark = Landmarks::findLandmark(building.bin);

    if (!landmark || landmark->tiers.empty())
        return 1;

    if (landmark == &tested || building.bin != landmark->bins.front())
        return 0;

    return Landmarks::LandmarkShape {*landmark, ground()}.looks.size();
}

template <typename Vertices, typename Filter>
auto positionsOf(const Vertices& vertices, Filter&& isWanted)
{
    auto positions = std::multiset<std::array<float, 3>> {};

    for (auto& vertex: vertices)
        if (isWanted(vertex))
            positions.insert(
                {vertex.position.x, vertex.position.y, vertex.position.z});

    return positions;
}

auto tLevels = test("BoxTowers/noneIsASingleBox") = []
{
    for (auto& tower: towers)
    {
        auto& landmark = landmarkOf(tower);
        auto tops = std::set<float> {};
        auto highest = 0.f;

        for (auto& tier: landmark.tiers)
        {
            tops.insert(tier.top);
            highest = std::max(highest, tier.top);
        }

        check(landmark.bins.size() == tower.numBins);
        check((int) tops.size() >= tower.fewestLevels);
        check(std::abs(highest - tower.roof) < 0.01f);
    }
};

auto tShapes = test("BoxTowers/tiersAreClosedAndFaceOutwards") = []
{
    for (auto& tower: towers)
        for (auto& tier: landmarkOf(tower).tiers)
        {
            auto isLeaning = !tier.topOutline.empty();
            auto numCorners = tier.outline.size();

            check(tier.top > tier.bottom);
            check(tier.storeys >= 1 && tier.storeys < 255);
            check(tier.faces.size() == numCorners * (isLeaning ? 2 : 1));
            check(Shapes::twiceSignedArea(tier.outline) < 0.0);

            if (isLeaning)
            {
                check(tier.bottom > 0.f);
                check(tier.topOutline.size() == numCorners);
                check(Shapes::twiceSignedArea(tier.topOutline) < 0.0);
            }
        }
};

auto tSupport = test("BoxTowers/noTierFloats") = []
{
    for (auto& tower: towers)
    {
        auto& tiers = landmarkOf(tower).tiers;

        for (auto& tier: tiers)
        {
            auto carries = [&](const Tier& lower)
            {
                return std::abs(lower.top - tier.bottom) < 0.01f
                       && standsOn(tier, lower);
            };

            check(tier.bottom == 0.f || std::ranges::any_of(tiers, carries));
        }
    }
};

auto tOutlines = test("BoxTowers/tiersStayInsideTheSurveyedOutline") = []
{
    for (auto& tower: towers)
    {
        auto& landmark = landmarkOf(tower);
        auto tile = World::TileArchive::embedded().load(tower.tile);
        auto surveyed = eacp::Vector<World::Ring> {};

        for (auto& building: tile.buildings)
            if (landmark.bins.contains(building.bin))
                surveyed.add(building.outline);

        check(surveyed.size() == tower.numBins);

        auto furthest = 0.f;
        auto include = [&](PointXZ local)
        {
            auto point = landmark.frame.toWorld(local);
            auto outside = std::numeric_limits<float>::max();

            for (auto& ring: surveyed)
                outside = std::min(outside, metresOutside(point, ring));

            furthest = std::max(furthest, outside);
        };

        for (auto& tier: landmark.tiers)
        {
            for (auto point: tier.outline)
                include(point);

            for (auto point: tier.topOutline)
                include(point);
        }

        check(furthest < tower.furthestOutsideTheSurvey);
    }
};

auto tNeighbours = test("BoxTowers/theRestOfTheTileStaysTheSame") = []
{
    for (auto& tower: towers)
    {
        auto& landmark = landmarkOf(tower);
        auto tile = World::TileArchive::embedded().load(tower.tile);
        auto others = tile;
        others.buildings.eraseIf([&](const World::Building& building)
                                 { return landmark.bins.contains(building.bin); });

        auto found =
            std::ranges::find(tile.buildings, tower.bin, &World::Building::bin);
        auto numBefore = 0;

        for (auto building = tile.buildings.begin(); building != found; ++building)
            numBefore += numRecordsOf(*building, landmark);

        auto drawn = meshesOf(tile);
        auto without = meshesOf(others);
        auto numRecords =
            drawn.walls.buildings.size() - without.walls.buildings.size();
        auto shape = Landmarks::LandmarkShape {landmark, ground()};
        check(numRecords == shape.looks.size());

        auto isOfAnother = [&](const auto& vertex)
        {
            auto building = (int) drawn.walls.walls[(int) vertex.wall].building;
            return building < numBefore || building >= numBefore + numRecords;
        };
        auto isAny = [](const auto&) { return true; };

        check(positionsOf(drawn.walls.vertices, isOfAnother)
              == positionsOf(without.walls.vertices, isAny));

        auto all = positionsOf(drawn.groundAndRoofs.vertices, isAny);
        auto rest = positionsOf(without.groundAndRoofs.vertices, isAny);
        check(all.size() > rest.size());
        check(std::ranges::includes(all, rest));

        check(drawn.roofDetails.waterTanks.vertices.size()
              == without.roofDetails.waterTanks.vertices.size());
        check(drawn.roofDetails.openParapets.size()
              == without.roofDetails.openParapets.size());
        check(drawn.roofDetails.joinedParapets.size()
              == without.roofDetails.joinedParapets.size());
    }
};

auto tNarrowSides = test("BoxTowers/steinwayTowerIsStoneOnItsNarrowSidesOnly") = []
{
    constexpr auto curtainWall = 7;
    constexpr auto hallTop = 47.78f;

    auto& landmark = *Landmarks::findLandmark(1023728);
    auto shape = Landmarks::LandmarkShape {landmark, ground()};
    auto numTowerTiers = 0;

    for (auto index = 0; index < landmark.tiers.size(); ++index)
    {
        auto& tier = landmark.tiers[index];

        if (tier.top <= hallTop || tier.outline[0].x < -4.f)
            continue;

        ++numTowerTiers;

        for (auto edge = 0; edge < tier.outline.size(); ++edge)
        {
            auto from = tier.outline[edge];
            auto to = tier.outline[(edge + 1) % tier.outline.size()];
            auto facesNorthOrSouth = from.z == to.z;
            auto& look = shape.looks[shape.sides[index][edge].look];

            check((look.walls.type == curtainWall) == facesNorthOrSouth);
        }
    }

    check(numTowerTiers == 14);
};

auto tStreetLevel = test("BoxTowers/aWalkerIsStoppedByTheDrawnLobby") = []
{
    struct Opened
    {
        int bin;
        World::TileKey tile;
        PointXZ openGround;
        PointXZ lobby;
    };

    constexpr auto opened =
        std::array {Opened {1090825, {-2, -25}, {15.f, 27.f}, {15.f, 20.f}},
                    Opened {1090122, {-12, -20}, {45.5f, 0.f}, {43.f, 0.f}}};

    for (auto& [bin, key, openGround, lobby]: opened)
    {
        auto tile = World::TileArchive::embedded().load(key);
        auto& frame = Landmarks::findLandmark(bin)->frame;
        auto numBuildings = tile.buildings.size();

        auto isStopped = [&](PointXZ local)
        { return Movement::Footprints {{&tile, 1}}.contains(frame.toWorld(local)); };

        check(isStopped(openGround));
        check(isStopped(lobby));

        Landmarks::openStreetLevel(tile.buildings);

        check(!isStopped(openGround));
        check(isStopped(lobby));
        check(tile.buildings.size() == numBuildings);
    }
};
} // namespace BoxTowersTests
