#include <blendiny/Movement/StandingPlace.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <numbers>

using namespace nano;

namespace StandingPlaceTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using World::PointXZ;
using World::Surface;

using Buildings = eacp::Vector<World::Building>;
using Ground = eacp::Vector<World::GroundLayer>;
using Tiles = eacp::Vector<World::Tile>;

constexpr auto quarterTurn = std::numbers::pi / 2.0;
constexpr auto firstRing = 0.58f;

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatCorner = PointXZ {4000.f, 0.f};

PointXZ onFlat(float x, float z)
{
    return {flatCorner.x + x, flatCorner.z + z};
}

float distanceBetween(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::Building block(PointXZ lowest, PointXZ highest)
{
    auto building = World::Building {};
    building.outline = rectangle(lowest, highest);
    return building;
}

World::GroundLayer groundRectangle(Surface surface, PointXZ lowest, PointXZ highest)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = rectangle(lowest, highest);
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

CollisionWorld flatWorld(const Ground& ground, const Buildings& buildings = {})
{
    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = ground;

    return {GroundLevels {Tiles {tile}},
            Footprints {{}, buildings},
            World::Terrain::embedded()};
}

CollisionWorld pavedWorld(const Buildings& buildings = {})
{
    return flatWorld({groundRectangle(Surface::Flags, {0, 0}, {160, 160})},
                     buildings);
}

const Tiles& cityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const CollisionWorld& city()
{
    static const auto world = CollisionWorld {GroundLevels {cityTiles()},
                                              Footprints {cityTiles()},
                                              World::Terrain::embedded()};
    return world;
}

struct Searches
{
    void search(PointXZ wanted)
    {
        ++numSearches;
        auto place = findStandingPlace(city(), wanted);

        if (!place)
            return;

        ++numFound;
        check(city().canStand(place->position, place->floor));
        check(place->floor == city().floorHeight(place->position));
        check(distanceBetween(place->position, wanted) < standingPlaceReach + 0.01f);
    }

    int numSearches = 0;
    int numFound = 0;
};

eacp::Vector<PointXZ> buildingMiddles(int tileStride)
{
    auto middles = eacp::Vector<PointXZ> {};

    for (auto index = 0; index < cityTiles().size(); index += tileStride)
        for (auto& building: cityTiles()[index].buildings)
        {
            auto footprint = Footprint {building};
            auto& [lowest, highest] = footprint.bounds;
            auto middle =
                PointXZ {(lowest.x + highest.x) / 2.f, (lowest.z + highest.z) / 2.f};

            if (footprint.contains(middle))
                middles.add(middle);
        }

    return middles;
}

auto tOpenGround = test("StandingPlace/openGroundIsUsedAsItIs") = []
{
    auto wanted = onFlat(50, 50);
    auto place = findStandingPlace(pavedWorld(), wanted);

    check(place.has_value());
    check(place->position == wanted);
    check(place->floor == 0.f);
};

auto tLooksAhead = test("StandingPlace/looksTowardsTheYawFirst") = []
{
    auto post = block(onFlat(49.9f, 49.9f), onFlat(50.1f, 50.1f));
    auto world = pavedWorld({post});
    auto wanted = onFlat(50, 50);

    auto ahead = findStandingPlace(world, wanted, 0.0);
    auto right = findStandingPlace(world, wanted, quarterTurn);

    check(ahead && ahead->position.z < wanted.z - 0.9f * firstRing);
    check(right && right->position.x > wanted.x + 0.9f * firstRing);
};

auto tClearOfWalls = test("StandingPlace/startsClearOfWalls") = []
{
    auto world = pavedWorld({block(onFlat(20, 20), onFlat(40, 40))});

    for (auto wanted: {onFlat(40.05f, 30), onFlat(40.3f, 30), onFlat(39, 30)})
    {
        auto place = findStandingPlace(world, wanted);
        check(place && place->position.x > flatCorner.x + 40.41f);
    }
};

auto tBuildingLot = test("StandingPlace/bareLandInABuildingLotIsPassedOver") = []
{
    auto world = flatWorld({groundRectangle(Surface::Land, {0, 0}, {160, 160}),
                            groundRectangle(Surface::Park, {80, 0}, {160, 160})});
    auto wanted = onFlat(75, 50);
    auto place = findStandingPlace(world, wanted);

    check(world.canStand(wanted, world.floorHeight(wanted)));
    check(place && place->position.x >= flatCorner.x + 80.f);
};

auto tReach = test("StandingPlace/nothingBeyondItsReachIsFound") = []
{
    auto world = flatWorld({groundRectangle(Surface::Water, {0, 0}, {150, 160}),
                            groundRectangle(Surface::Flags, {150, 0}, {160, 160})});

    check(findStandingPlace(world, onFlat(60, 80)).has_value());
    check(!findStandingPlace(world, onFlat(40, 80)).has_value());
};

auto tRoad = test("StandingPlace/aRoadInTheCityIsUsedAsItIs") = []
{
    auto road = PointXZ {-591.257f, -7024.59f};
    auto place = findStandingPlace(city(), road);

    check(place && place->position == road);
    check(place && std::abs(place->floor - 26.035f) < 0.002f);
};

auto tBuildings = test("StandingPlace/isFoundFromInsideRealBuildings") = []
{
    auto searches = Searches {};

    for (auto middle: buildingMiddles(10))
        searches.search(middle);

    check(searches.numSearches > 3000);
    check(searches.numFound > searches.numSearches * 0.995);
};

auto tWater = test("StandingPlace/isFoundFromTheShoreButNotFromMidRiver") = []
{
    auto pond = PointXZ {-900.f, -6300.f};
    auto hudsonEdge = PointXZ {-2250.f, -3000.f};
    auto middleOfTheHudson = PointXZ {-2750.f, -3000.f};
    auto middleOfTheEastRiver = PointXZ {1750.f, -3000.f};

    check(findStandingPlace(city(), pond).has_value());
    check(findStandingPlace(city(), hudsonEdge).has_value());
    check(!findStandingPlace(city(), middleOfTheHudson).has_value());
    check(!findStandingPlace(city(), middleOfTheEastRiver).has_value());

    auto alongTheShore = Searches {};

    for (auto& ring: World::CityPlan::embedded().shoreline)
        for (auto point: ring)
            alongTheShore.search(point);

    check(alongTheShore.numFound > 1300);
};
} // namespace StandingPlaceTests
