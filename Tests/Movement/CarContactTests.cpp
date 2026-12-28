#include <blendiny/Movement/CarContact.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Maths/Constants.h>
#include <eacp/Core/Utils/Time.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <random>

using namespace nano;

namespace CarContactTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::Maths::nearlyEqual;
using World::PointXZ;
using World::Surface;

using Buildings = eacp::Vector<World::Building>;
using Tiles = eacp::Vector<World::Tile>;

constexpr auto pi = std::numbers::pi;
constexpr auto eastwards = pi / 2.0;
constexpr auto bumper = 2.22;
constexpr auto fullThrottle = DriverInput {.throttle = 1.0};

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatX = 4000.0;

// Between neighbouring floats there, which the ground queries take.
constexpr auto floatStep = 0.00025;

World::Ring band(float west, float east)
{
    return {{west, 0.f}, {east, 0.f}, {east, 160.f}, {west, 160.f}};
}

struct Strip
{
    Surface surface = Surface::Asphalt;
    float west = 0.f;
    float east = 160.f;
};

CollisionWorld worldOf(std::initializer_list<Strip> strips,
                       const Buildings& buildings = {})
{
    auto tile = World::Tile {};
    tile.key = flatTile;

    for (auto& strip: strips)
    {
        auto layer = World::GroundLayer {};
        layer.surface = (int) strip.surface;
        layer.points = band(strip.west, strip.east);
        layer.triangleIndices = {0, 2, 1, 0, 3, 2};
        tile.ground.add(layer);
    }

    return {GroundLevels {Tiles {tile}},
            Footprints {{}, buildings},
            World::Terrain::embedded()};
}

// The wall faces west, 100 m into the tile.
constexpr auto wallX = 100.0;

CollisionWorld walledWorld()
{
    auto building = World::Building {};
    building.outline = band((float) (flatX + wallX), (float) flatX + 120.f);
    return worldOf({{Surface::Flags}}, {building});
}

Car carAt(double x, double z, double yaw, double speed = 0.0)
{
    return {.x = flatX + x, .z = z, .yaw = yaw, .speed = speed};
}

double tileX(const Car& car)
{
    return car.x - flatX;
}

bool staysOnFreeGround(Car& car,
                       const DriverInput& input,
                       const CollisionWorld& world,
                       double seconds,
                       int framesPerSecond = 60)
{
    auto isFree = true;
    auto numFrames = std::lround(seconds * framesPerSecond);

    for (auto frame = 0L; frame < numFrames; ++frame)
    {
        car.advance(input, {}, world, 1.0 / framesPerSecond);
        isFree = isFree && canPlaceCar(world, car.pose());
    }

    return isFree;
}

auto tKerb = test("CarContact/mountsAKerbWithoutSlowing") = []
{
    for (auto surface:
         {Surface::Flags, Surface::Land, Surface::Stone, Surface::Turf})
    {
        auto world =
            worldOf({{Surface::Asphalt, 0.f, 60.f}, {surface, 60.f, 160.f}});
        auto car = carAt(50.0, 80.0, eastwards);
        auto onOpenRoad = car;

        check(staysOnFreeGround(car, fullThrottle, world, 4.0));

        for (auto frame = 0; frame < 240; ++frame)
            onOpenRoad.advance(fullThrottle, {}, 1.0 / 60.0);

        check(tileX(car) > 70.0);
        check(car.x == onOpenRoad.x);
        check(car.speed == onOpenRoad.speed);
        check(!car.lastHit);
    }
};

auto tGrass = test("CarContact/stopsWhereTheGroundCannotBeDrivenOn") = []
{
    for (auto surface: {Surface::Park,
                        Surface::Trail,
                        Surface::Playing,
                        Surface::Water,
                        Surface::Sand,
                        Surface::Rail})
        for (auto speed: {0.0, 3.0, 10.0, 20.0})
        {
            auto world =
                worldOf({{Surface::Asphalt, 0.f, 60.f}, {surface, 60.f, 160.f}});
            auto car = carAt(50.0, 80.0, eastwards, speed);

            check(staysOnFreeGround(car, fullThrottle, world, 8.0));
            check(tileX(car) + bumper < 60.0 + floatStep);
            check(tileX(car) + bumper > 59.9);
            check(car.speed < 0.1);
            check(car.lastHit.has_value());
        }
};

auto tNoGround = test("CarContact/stopsWhereTheGroundEnds") = []
{
    auto world = worldOf({{Surface::Asphalt, 0.f, 60.f}});
    auto car = carAt(50.0, 80.0, eastwards);

    check(staysOnFreeGround(car, fullThrottle, world, 8.0));
    check(tileX(car) + bumper < 60.0 + floatStep);
};

auto tRoadUnderBuilding = test("CarContact/aRoadLeadsUnderABuilding") = []
{
    auto building = World::Building {};
    building.outline = band((float) flatX + 60.f, (float) flatX + 80.f);
    auto world = worldOf({{Surface::Asphalt}}, {building});

    check(world.canDrive({(float) flatX + 70.f, 80.f}));
    check(!world.canStand({(float) flatX + 70.f, 80.f}, 0.f));
};

auto tRoadBlocked = test("CarContact/aBuildingThatBlocksRoadsStopsACar") = []
{
    auto building = World::Building {};
    building.outline = band((float) flatX + 60.f, (float) flatX + 80.f);
    building.blocksRoads = true;
    auto world = worldOf({{Surface::Asphalt}}, {building});
    auto inside = PointXZ {(float) flatX + 70.f, 80.f};

    check(!world.isRoad(inside));
    check(!world.canDrive(inside));
    check(world.isInsideBuilding(inside));

    for (auto speed: {0.0, 10.0, 20.0})
    {
        auto car = carAt(50.0, 80.0, eastwards, speed);

        check(staysOnFreeGround(car, fullThrottle, world, 8.0));
        check(tileX(car) + bumper < 60.0 + floatStep);
        check(tileX(car) + bumper > 59.9);
        check(car.lastHit.has_value());
    }
};

auto tLikeAWall = test("CarContact/aBlockedRoadIsLikeAnyWall") = []
{
    auto building = World::Building {};
    building.outline = band((float) (flatX + wallX), (float) flatX + 120.f);
    building.blocksRoads = true;
    auto blockedRoad = worldOf({{Surface::Asphalt}}, {building});
    auto walledPaving = walledWorld();

    for (auto speed: {5.0, 12.0, 24.0})
        for (auto angle: {-0.8, 0.0, 0.3})
        {
            auto onRoad = carAt(90.0, 80.0, eastwards + angle, speed);
            auto onPaving = onRoad;

            for (auto frame = 0; frame < 180; ++frame)
            {
                onRoad.advance(fullThrottle, {}, blockedRoad, 1.0 / 60.0);
                onPaving.advance(fullThrottle, {}, walledPaving, 1.0 / 60.0);
                check(onRoad.x == onPaving.x && onRoad.z == onPaving.z);
                check(onRoad.yaw == onPaving.yaw && onRoad.speed == onPaving.speed);
            }

            check(onRoad.lastHit.has_value());
        }
};

auto tWall = test("CarContact/noSampledPointEntersAWall") = []
{
    auto world = walledWorld();

    for (auto framesPerSecond: {15, 60, 120})
        for (auto speed: {0.5, 5.0, 12.0, 24.0})
            for (auto angle = -1.4; angle < 1.5; angle += 0.2)
                for (auto steering: {-1.0, 0.0, 1.0})
                {
                    auto car = carAt(85.0, 80.0, eastwards + angle, speed);
                    auto input = DriverInput {.throttle = 1.0, .steering = steering};

                    check(
                        staysOnFreeGround(car, input, world, 3.0, framesPerSecond));
                }
};

auto tHeadOn = test("CarContact/aHeadOnHitStopsAtTheWall") = []
{
    auto world = walledWorld();

    for (auto framesPerSecond: {15, 60, 120})
        for (auto speed: {2.0, 12.0, 24.0})
        {
            auto car = carAt(80.0, 80.0, eastwards, speed);
            check(staysOnFreeGround(car, fullThrottle, world, 8.0, framesPerSecond));

            check(tileX(car) + bumper > wallX - 0.1);
            check(std::abs(car.speed) < 0.1);
            check(nearlyEqual(car.z, 80.0, 0.001));
            check(nearlyEqual(car.yaw, eastwards, 0.001));
        }
};

auto tReverseIntoWall = test("CarContact/reversingStopsAtTheWallToo") = []
{
    auto world = walledWorld();
    auto car = carAt(90.0, 80.0, -eastwards);

    check(staysOnFreeGround(car, {.brake = 1.0}, world, 6.0));
    check(tileX(car) + bumper > wallX - 0.1);
    check(std::abs(car.speed) < 0.1);
};

auto tBackAway = test("CarContact/aStoppedCarCanBackAway") = []
{
    auto world = walledWorld();
    auto car = carAt(90.0, 80.0, eastwards, 10.0);

    staysOnFreeGround(car, fullThrottle, world, 5.0);
    check(staysOnFreeGround(car, {.brake = 1.0}, world, 3.0));
    check(tileX(car) < 90.0);
};

auto tPedals = test("CarContact/aHardHitCutsThePedalsForAMoment") = []
{
    auto car = carAt(0.0, 0.0, eastwards, 10.0);
    collide(car, {.normal = {-1.0, 0.0}, .along = 1.0}, 0.0, 1.0 / 60.0);

    check(nearlyEqual(car.secondsWithoutPedals, 0.208 + 0.18, 1e-9));
    check(nearlyEqual(car.lastHit->closingSpeed, 10.0, 1e-9));
    check(car.speed < 0.0);
    check(car.speed > -2.0);

    auto speed = car.speed;
    car.advance(fullThrottle, {}, 0.1);
    check(nearlyEqual(car.speed, speed + 0.345, 1e-9));
};

auto tCorner = test("CarContact/aHitOnACornerTurnsTheCarAway") = []
{
    auto car = carAt(0.0, 0.0, 0.0, 10.0);
    collide(car, {.normal = {0.0, 1.0}, .along = 0.7, .across = 1.0}, 0.0, 0.01);

    // Its front right corner stops, so the rest swings clockwise around it.
    check(car.spin > 0.5);
    check(car.speed < 10.0);
};

Car carAfterAGlance(int framesPerSecond)
{
    auto world = walledWorld();
    auto car = carAt(96.0, 150.0, 0.15, 14.0);
    auto input = DriverInput {.throttle = 0.4};

    check(staysOnFreeGround(car, input, world, 4.0, framesPerSecond));
    return car;
}

auto tGlance = test("CarContact/aGlancingHitSlidesAlongTheWall") = []
{
    for (auto framesPerSecond: {15, 60, 120})
    {
        auto car = carAfterAGlance(framesPerSecond);

        check(car.lastHit.has_value());
        check(car.z < 110.0);
        check(car.speed > 8.0);
        check(car.yaw < 0.1);
        check(tileX(car) > 90.0);
    }
};

auto tFrameRate = test("CarContact/theFrameRateBarelyChangesAGlance") = []
{
    auto reference = carAfterAGlance(120);

    for (auto framesPerSecond: {15, 60})
    {
        auto car = carAfterAGlance(framesPerSecond);

        check(std::hypot(car.x - reference.x, car.z - reference.z) < 1.0);
        check(nearlyEqual(car.speed, reference.speed, 0.5));
        check(nearlyEqual(car.yaw, reference.yaw, 0.05));
    }
};

const Tiles& fifthAvenueTiles()
{
    static const auto tiles = []
    {
        auto archive = World::TileArchive::embedded();
        auto result = Tiles {};

        for (auto key: archive.keys())
            if (key.i >= -9 && key.i <= 1 && key.j >= -38 && key.j <= -20)
                result.add(archive.load(key));

        return result;
    }();

    return tiles;
}

const Footprints& avenueBuildings()
{
    static const auto footprints = Footprints {fifthAvenueTiles()};
    return footprints;
}

const CollisionWorld& avenueWorld()
{
    static const auto world = CollisionWorld {GroundLevels {fifthAvenueTiles()},
                                              avenueBuildings(),
                                              World::Terrain::embedded()};
    return world;
}

// Southbound in a lane of Fifth Avenue at 49th Street or so.
Car carOnFifthAvenue()
{
    return {.x = -456.364, .z = -4999.275, .yaw = 3.076028};
}

int numPointsInBuildings(const Car& car)
{
    return (int) std::ranges::count_if(
        sampledPoints(car.pose()),
        [](PlanVector point)
        { return avenueBuildings().contains(point.rounded()); });
}

struct DriveStage
{
    DriverInput input;
    double seconds = 0.0;
};

auto tAvenue = test("CarContact/aDriveDownFifthAvenueStaysOutOfBuildings") = []
{
    auto stages =
        eacp::Vector<DriveStage> {{{.throttle = 1.0}, 15.0},
                                  {{.throttle = 1.0, .steering = 0.6}, 3.0},
                                  {{.throttle = 1.0}, 4.0},
                                  {{.brake = 1.0, .steering = 0.6}, 4.0},
                                  {{.throttle = 1.0, .steering = -1.0}, 6.0},
                                  {{.throttle = 1.0}, 5.0},
                                  {{.brake = 1.0, .steering = -1.0}, 4.0},
                                  {{.throttle = 1.0, .steering = 1.0}, 6.0}};

    for (auto framesPerSecond: {15, 60, 120})
    {
        auto car = carOnFifthAvenue();
        auto start = car;
        auto road = RoadConditions {.laneYaw = start.yaw};
        auto numInside = 0;
        auto metresDownTheAvenue = 0.0;

        check(canPlaceCar(avenueWorld(), car.pose()));

        for (auto& stage: stages)
        {
            auto numFrames = std::lround(stage.seconds * framesPerSecond);

            for (auto frame = 0L; frame < numFrames; ++frame)
            {
                car.advance(stage.input, road, avenueWorld(), 1.0 / framesPerSecond);
                numInside += numPointsInBuildings(car);

                if (!car.lastHit)
                    metresDownTheAvenue =
                        std::hypot(car.x - start.x, car.z - start.z);
            }
        }

        check(numInside == 0);
        check(metresDownTheAvenue > 250.0);
        check(car.lastHit.has_value());
    }
};

struct RandomDrives
{
    int numFrames = 0;
    int numMisplaced = 0;
    int numHits = 0;
    double metres = 0.0;
    double microsecondsPerUpdate = 0.0;
};

RandomDrives driveAtRandom(int numCars, int framesEach)
{
    auto random = std::minstd_rand {7};
    auto tileIndex =
        std::uniform_int_distribution {0, fifthAvenueTiles().size() - 1};
    auto withinTile = std::uniform_real_distribution {0.f, 160.f};
    auto anyYaw = std::uniform_real_distribution {-pi, pi};
    auto anySteering = std::uniform_real_distribution {-1.0, 1.0};
    auto oneInFour = std::uniform_int_distribution {0, 3};
    auto result = RandomDrives {};
    auto milliseconds = 0.0;

    for (auto count = 0; count < numCars;)
    {
        auto origin = fifthAvenueTiles()[tileIndex(random)].key.origin();
        auto car = Car {.x = origin.x + withinTile(random),
                        .z = origin.z + withinTile(random),
                        .yaw = anyYaw(random)};

        if (!canPlaceCar(avenueWorld(), car.pose()))
            continue;

        ++count;
        auto input = DriverInput {};

        for (auto frame = 0; frame < framesEach; ++frame)
        {
            if (frame % 60 == 0)
            {
                auto reverses = oneInFour(random) == 0;
                input = {.throttle = reverses ? 0.0 : 1.0,
                         .brake = reverses ? 1.0 : 0.0,
                         .steering = anySteering(random)};
            }

            auto before = car;
            auto stopwatch = eacp::Time::Stopwatch {};
            car.advance(input, {}, avenueWorld(), 1.0 / 60.0);
            milliseconds += stopwatch.elapsedMilliseconds();

            auto isNewHit = car.lastHit && car.lastHit->secondsAgo < 1.0 / 60.0;

            ++result.numFrames;
            result.numMisplaced += canPlaceCar(avenueWorld(), car.pose()) ? 0 : 1;
            result.numHits += isNewHit ? 1 : 0;
            result.metres += std::hypot(car.x - before.x, car.z - before.z);
        }
    }

    result.microsecondsPerUpdate = milliseconds * 1000.0 / result.numFrames;
    return result;
}

auto tLightPush = test("CarContact/makesWayForACarThatItDoesNotKnockAway") = []
{
    constexpr auto overlap = 0.005;
    auto world = worldOf({{}});
    auto car = Car {};
    car.x = flatX + 80.0;
    car.z = 80.0;

    auto body = bodyOf(car);
    auto other = Body::box(
        {car.x + body.halfWidth + 0.94 - overlap, car.z, 0.0}, 2.36, 0.94, 1490.0);
    auto start = other.pose;
    separate(car, std::span {&other, 1}, world, 1.0 / 60.0);

    check(other.pose.x == start.x && other.pose.z == start.z);
    check(!contactBetween(bodyOf(car), other));
    check(car.x > flatX + 80.0 - 2.0 * overlap);
};

auto tLittleRoom = test("CarContact/sharesTheWayWhenItHasTooLittleRoomAlone") = []
{
    constexpr auto overlap = 0.02;
    constexpr auto room = 0.015;
    auto world = worldOf({{.east = 100.f}});
    auto car = Car {};
    car.x = flatX + 90.0;
    car.z = 80.0;

    while (canPlaceCar(world, {car.x + room, car.z, car.yaw}))
        car.x += 0.001;

    car.x -= 0.001;

    auto body = bodyOf(car);
    auto other = Body::box(
        {car.x - body.halfWidth - 0.94 + overlap, car.z, 0.0}, 2.36, 0.94, 1490.0);
    auto carStart = car.x;
    auto otherStart = other.pose.x;
    separate(car, std::span {&other, 1}, world, 1.0 / 60.0);

    check(!contactBetween(bodyOf(car), other));
    check(canPlaceCar(world, car.pose()));
    check(car.x > carStart && car.x < carStart + room);
    check(other.pose.x < otherStart && other.pose.x > otherStart - overlap);
};

auto tRandomDrives = test("CarContact/randomDrivesAreQuickAndNeverEndInAWall") = []
{
    constexpr auto farAboveTheUsualMicroseconds = 200.0;

    auto drives = driveAtRandom(200, 1200);

    check(drives.numMisplaced == 0);
    check(drives.numHits > 200);
    check(drives.metres > 10000.0);
    check(drives.microsecondsPerUpdate < farAboveTheUsualMicroseconds);
};
} // namespace CarContactTests
