#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Time.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace nano;

namespace CollisionWorldTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using World::PointXZ;

using Buildings = eacp::Vector<World::Building>;
using Tiles = eacp::Vector<World::Tile>;

constexpr auto pi = std::numbers::pi;
constexpr auto clearance = CollisionWorld::wallClearance;
constexpr auto framesPerSecond = 60;
constexpr auto walkSpeed = 2.25;
constexpr auto runSpeed = 5.9;

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatCorner = PointXZ {4000.f, 0.f};

PointXZ onFlat(float x, float z)
{
    return {flatCorner.x + x, flatCorner.z + z};
}

PlanVector planVector(PointXZ point)
{
    return {point.x, point.z};
}

double distanceBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

PlanVector facing(double yaw, double length)
{
    return {std::sin(yaw) * length, -std::cos(yaw) * length};
}

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::Building buildingOf(World::Ring outline)
{
    auto building = World::Building {};
    building.outline = std::move(outline);
    return building;
}

World::GroundLayer groundRectangle(int surface, PointXZ lowest, PointXZ highest)
{
    auto layer = World::GroundLayer {};
    layer.surface = surface;
    layer.points = rectangle(lowest, highest);
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

CollisionWorld flatWorld(const Buildings& buildings)
{
    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = {groundRectangle(1, {0, 0}, {150, 160}),
                   groundRectangle(6, {150, 0}, {160, 160})};

    return {GroundLevels {Tiles {tile}},
            Footprints {{}, buildings},
            World::Terrain::embedded()};
}

const Tiles& cityTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const Footprints& cityFootprints()
{
    static const auto footprints = Footprints {cityTiles()};
    return footprints;
}

const CollisionWorld& city()
{
    static const auto world = CollisionWorld {
        GroundLevels {cityTiles()}, cityFootprints(), World::Terrain::embedded()};
    return world;
}

bool canStandOnFloor(const CollisionWorld& world, PointXZ point)
{
    return world.canStand(point, world.floorHeight(point));
}

PlanVector closestOnEdge(PlanVector from, PlanVector to, PlanVector point)
{
    auto x = to.x - from.x;
    auto z = to.z - from.z;
    auto squared = x * x + z * z;

    if (squared == 0.0)
        return from;

    auto along = ((point.x - from.x) * x + (point.z - from.z) * z) / squared;
    along = std::clamp(along, 0.0, 1.0);

    return {from.x + x * along, from.z + z * along};
}

double distanceToRing(const World::Ring& ring, PlanVector point)
{
    auto distance = 1e9;
    auto previous = planVector(ring.back());

    for (auto ringPoint: ring)
    {
        auto corner = planVector(ringPoint);
        auto closest = closestOnEdge(previous, corner, point);
        distance = std::min(distance, distanceBetween(closest, point));
        previous = corner;
    }

    return distance;
}

// A walker as section 2.6 of Docs/Port/Gameplay.md describes it, on the ground.
struct TestWalker
{
    TestWalker(const CollisionWorld& worldToUse, PointXZ start)
        : world(worldToUse)
        , position(planVector(start))
        , feet(world.floorHeight(start))
    {
    }

    void advance(double yaw, double speed)
    {
        auto length = speed / framesPerSecond;
        auto parts = (int) std::ceil(length / CollisionWorld::longestStep);

        for (auto part = 0; part < parts; ++part)
            position =
                world.translate(position, facing(yaw, length / parts), (float) feet);

        auto floor = (double) world.floorHeight(position.rounded());
        feet += (floor - feet) * (1.0 - std::exp(-18.0 / framesPerSecond));
    }

    void walk(double yaw, double speed, double seconds)
    {
        for (auto frame = 0; frame < (int) (seconds * framesPerSecond); ++frame)
            advance(yaw, speed);
    }

    const CollisionWorld& world;
    PlanVector position;
    double feet = 0.0;
};

auto tPlaces = test("CollisionWorld/standsOnlyOnDryGroundOutsideBuildings") = []
{
    auto road = PointXZ {-591.257f, -7024.59f};
    auto pond = PointXZ {-900.f, -6300.f};
    auto missingTile = PointXZ {0.f, 3000.f};

    check(canStandOnFloor(city(), road));
    check(!canStandOnFloor(city(), pond));
    check(!canStandOnFloor(city(), missingTile));
    check(std::abs(city().floorHeight(road) - 26.035f) < 0.002f);
};

auto tSea = test("CollisionWorld/waterBlocksLikeAWall") = []
{
    auto world = flatWorld({});
    check(canStandOnFloor(world, onFlat(149.9f, 50)));
    check(!canStandOnFloor(world, onFlat(150.1f, 50)));

    auto walker = TestWalker {world, onFlat(149, 50)};
    walker.walk(0.25 * pi, walkSpeed, 4.0);

    check(walker.position.x > flatCorner.x + 149.8);
    check(walker.position.x < flatCorner.x + 150.001);
    check(walker.position.z < 45.0);
};

auto tDrop = test("CollisionWorld/steppingOffAHighLedgeIsRefused") = []
{
    auto world = flatWorld({});
    check(world.canStand(onFlat(50, 50), 0.71f));
    check(!world.canStand(onFlat(50, 50), 0.73f));
    check(world.canStand(onFlat(50, 50), -5.f));

    auto road = PointXZ {-591.257f, -7024.59f};
    auto terrain = World::Terrain::embedded().heightAt(road);
    check(city().canStand(road, terrain + 0.71f));
    check(!city().canStand(road, terrain + 0.73f));
};

auto tRealBuildings = test("CollisionWorld/realBuildingsBlockButNotTheirYards") = []
{
    auto numBlocked = 0;
    auto numYardsToStandIn = 0;

    for (auto& tile: cityTiles())
        for (auto& building: tile.buildings)
        {
            auto footprint = Footprint {building};
            auto bounds = footprint.bounds;
            auto middle = PointXZ {(bounds.lowest.x + bounds.highest.x) / 2.f,
                                   (bounds.lowest.z + bounds.highest.z) / 2.f};

            if (footprint.contains(middle))
            {
                check(!canStandOnFloor(city(), middle));
                ++numBlocked;
            }

            for (auto& hole: building.holes)
            {
                auto yard = PlanBounds::of(hole);
                auto inYard = PointXZ {(yard.lowest.x + yard.highest.x) / 2.f,
                                       (yard.lowest.z + yard.highest.z) / 2.f};

                if (isInside(hole, inYard) && canStandOnFloor(city(), inYard))
                    ++numYardsToStandIn;
            }
        }

    check(numBlocked > 30000);
    check(numYardsToStandIn > 100);
};

auto tStraightWall = test("CollisionWorld/aWallStopsAWalkerAtItsClearance") = []
{
    auto world = flatWorld({buildingOf(rectangle(onFlat(40, 40), onFlat(60, 60)))});

    for (auto speed: {walkSpeed, runSpeed})
    {
        auto walker = TestWalker {world, onFlat(50, 63)};
        walker.walk(0.0, speed, 4.0);

        check(std::abs(walker.position.z - (60.0 + clearance)) < 1e-6);
        check(std::abs(walker.position.x - (flatCorner.x + 50.0)) < 1e-6);
    }
};

auto tSlide = test("CollisionWorld/aDiagonalWalkSlidesAlongAWall") = []
{
    auto world = flatWorld({buildingOf(rectangle(onFlat(20, 40), onFlat(80, 60)))});
    auto walker = TestWalker {world, onFlat(50, 60.3f)};
    walker.walk(0.25 * pi, walkSpeed, 4.0);

    auto expected = 50.0 + 4.0 * walkSpeed * std::sin(0.25 * pi);

    check(std::abs(walker.position.z - (60.0 + clearance)) < 1e-6);
    check(std::abs(walker.position.x - flatCorner.x - expected) < 0.01);
};

void checkSettlesInACorner(const CollisionWorld& world,
                           const World::Building& building,
                           PointXZ start,
                           double yaw)
{
    for (auto speed: {walkSpeed, runSpeed})
        for (auto offset: {-0.6, -0.2, 0.0, 0.2, 0.6})
        {
            auto walker = TestWalker {world, start};
            walker.walk(yaw + offset, speed, 30.0);
            auto settled = walker.position;

            for (auto frame = 0; frame < framesPerSecond; ++frame)
            {
                walker.advance(yaw + offset, speed);
                check(distanceBetween(walker.position, settled) < 0.001);
            }

            check(distanceToRing(building.outline, walker.position)
                  > clearance - 0.001);

            walker.walk(yaw + pi, speed, 1.0);
            check(distanceBetween(walker.position, settled) > 0.9 * speed);
        }
}

auto tInnerCorner = test("CollisionWorld/anInnerCornerNeitherShakesNorTraps") = []
{
    auto square = buildingOf({onFlat(20, 20),
                              onFlat(80, 20),
                              onFlat(80, 40),
                              onFlat(40, 40),
                              onFlat(40, 80),
                              onFlat(20, 80)});

    checkSettlesInACorner(
        flatWorld({square}), square, onFlat(44, 44.5f), -0.25 * pi);
};

auto tAcuteCorner = test("CollisionWorld/aSharpInnerCornerDoesNotShake") = []
{
    // The two walls meet at 45 degrees.
    auto wedge = buildingOf({onFlat(20, 20),
                             onFlat(80, 20),
                             onFlat(80, 40),
                             onFlat(40, 40),
                             onFlat(80, 80),
                             onFlat(20, 80)});
    auto world = flatWorld({wedge});
    auto walker = TestWalker {world, onFlat(50, 44)};
    walker.walk(-0.375 * pi, runSpeed, 5.0);
    auto settled = walker.position;

    for (auto frame = 0; frame < framesPerSecond; ++frame)
    {
        walker.advance(-0.375 * pi, runSpeed);
        check(distanceBetween(walker.position, settled) < 0.02);
    }

    walker.walk(0.625 * pi, runSpeed, 1.0);
    check(distanceBetween(walker.position, settled) > 5.0);
};

auto tCourtyard = test("CollisionWorld/courtyardWallsKeepTheSameClearance") = []
{
    auto building = buildingOf(rectangle(onFlat(20, 20), onFlat(80, 80)));
    building.holes.add(rectangle(onFlat(40, 40), onFlat(60, 60)));
    auto world = flatWorld({building});

    check(canStandOnFloor(world, onFlat(50, 50)));

    auto walker = TestWalker {world, onFlat(50, 50)};
    walker.walk(0.0, walkSpeed, 6.0);
    check(std::abs(walker.position.z - (40.0 + clearance)) < 1e-6);

    walker.walk(0.25 * pi, walkSpeed, 10.0);
    check(std::abs(walker.position.z - (40.0 + clearance)) < 1e-6);
    check(std::abs(walker.position.x - (flatCorner.x + 60.0 - clearance)) < 1e-6);
};

// Leans on each wall in turn from the side that is free. Returns the steps taken.
int walkAroundTheWalls(const CollisionWorld& world, const Footprint& building)
{
    auto numSteps = 0;
    auto previous = building.outline.back();

    for (auto corner: building.outline)
    {
        auto alongX = (double) corner.x - previous.x;
        auto alongZ = (double) corner.z - previous.z;
        auto length = std::hypot(alongX, alongZ);

        for (auto side: {-1.0, 1.0})
        {
            if (length < 1.0)
                continue;

            auto normal =
                PlanVector {side * alongZ / length, -side * alongX / length};
            auto start = PlanVector {previous.x + normal.x * 0.3,
                                     previous.z + normal.z * 0.3};

            if (!canStandOnFloor(world, start.rounded()))
                continue;

            auto position = start;
            auto step = PlanVector {(0.8 * alongX / length - 0.6 * normal.x) * 0.1,
                                    (0.8 * alongZ / length - 0.6 * normal.z) * 0.1};

            for (auto count = 0; count < (int) (length / 0.08); ++count)
            {
                auto feet = world.floorHeight(position.rounded());
                position = world.translate(position, step, feet);
                check(!cityFootprints().contains(position.rounded()));
                ++numSteps;
            }
        }

        previous = corner;
    }

    return numSteps;
}

auto tAroundBuildings = test("CollisionWorld/walkingAroundABuildingStaysOut") = []
{
    auto numSteps = 0;

    for (auto index = 0; index < cityTiles().size(); index += 40)
        for (auto& building: cityTiles()[index].buildings)
            numSteps += walkAroundTheWalls(city(), Footprint {building});

    check(numSteps > 100000);
};

struct RandomWalk
{
    int numSteps = 0;
    int numStepsInside = 0;
    int numFloorsRefused = 0;
    double metres = 0.0;
};

RandomWalk walkAtRandom(int numWalkers, int stepsEach)
{
    auto random = std::minstd_rand {11};
    auto tileIndex = std::uniform_int_distribution {0, cityTiles().size() - 1};
    auto withinTile = std::uniform_real_distribution {0.f, 160.f};
    auto anyYaw = std::uniform_real_distribution {-pi, pi};
    auto smallTurn = std::uniform_real_distribution {-0.3, 0.3};
    auto result = RandomWalk {};

    for (auto count = 0; count < numWalkers;)
    {
        auto origin = cityTiles()[tileIndex(random)].key.origin();
        auto start =
            PointXZ {origin.x + withinTile(random), origin.z + withinTile(random)};

        if (!canStandOnFloor(city(), start))
            continue;

        ++count;
        auto walker = TestWalker {city(), start};
        auto yaw = anyYaw(random);

        for (auto step = 0; step < stepsEach; ++step)
        {
            yaw += step % 200 == 0 ? anyYaw(random) : smallTurn(random);

            auto before = walker.position;
            walker.advance(yaw, runSpeed);

            auto point = walker.position.rounded();
            auto isInsideABuilding = cityFootprints().contains(point);

            ++result.numSteps;
            result.numStepsInside += isInsideABuilding ? 1 : 0;
            result.numFloorsRefused += canStandOnFloor(city(), point) ? 0 : 1;
            result.metres += distanceBetween(before, walker.position);
        }
    }

    return result;
}

auto tRandomWalk = test("CollisionWorld/aRandomWalkNeverEndsInABuilding") = []
{
    auto walk = walkAtRandom(200, 1000);

    check(walk.numSteps == 200000);
    check(walk.numStepsInside == 0);
    check(walk.numFloorsRefused == 0);
    check(walk.metres > 5000.0);
};

struct ReferenceWalk
{
    PointXZ start;
    double yaw = 0.0;
    double speed = 0.0;
    double seconds = 0.0;
    PlanVector end;
    double eye = 0.0;
};

auto tReference = test("CollisionWorld/realWalksEndWhereTheReferenceDoes") = []
{
    constexpr auto eyeAboveFeet = 1.655;
    constexpr auto tolerance = 0.02;

    auto walks = eacp::Vector<ReferenceWalk> {
        {{-591.257f, -7024.59f}, 0.0, 2.25, 4, {-591.257, -7033.590}, 27.690},
        {{-605.f, -3804.f}, 0.3, 2.25, 10, {-597.956, -3819.322}, 23.365},
        {{-456.364f, -4999.275f}, pi / 2, 5.9, 10, {-447.672, -4996.026}, 17.483},
        {{-900.f, -6200.f}, 0.0, 2.25, 40, {-889.721, -6283.634}, 18.782}};

    for (auto& walk: walks)
    {
        auto walker = TestWalker {city(), walk.start};
        walker.walk(walk.yaw, walk.speed, walk.seconds);

        check(distanceBetween(walker.position, walk.end) < tolerance);
        check(std::abs(walker.feet + eyeAboveFeet - walk.eye) < tolerance);
    }
};

auto tSpeed = test("CollisionWorld/translatingAcrossTheCityIsQuick") = []
{
    constexpr auto farAboveTheUsualMicroseconds = 100.0;

    auto starts = eacp::Vector<PlanVector> {};

    for (auto& tile: cityTiles())
        for (auto& building: tile.buildings)
        {
            auto corner = building.outline[0];
            auto beside = PointXZ {corner.x + 0.3f, corner.z + 0.3f};

            if (canStandOnFloor(city(), beside))
                starts.add(planVector(beside));
        }

    auto distance = 0.0;
    auto stopwatch = eacp::Time::Stopwatch {};

    for (auto start: starts)
        for (auto yaw: {0.0, 1.0, 2.0, 3.0, 4.0, 5.0})
            distance += distanceBetween(
                start, city().translate(start, facing(yaw, 0.1), -100.f));

    auto microseconds =
        stopwatch.elapsedMilliseconds() * 1000.0 / (starts.size() * 6.0);

    check(microseconds < farAboveTheUsualMicroseconds);
    check(distance > 0.0);
};
} // namespace CollisionWorldTests
