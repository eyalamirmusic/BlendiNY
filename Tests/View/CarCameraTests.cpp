#include <blendiny/Movement/CarContact.h>
#include <blendiny/View/CarCamera.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace nano;

namespace CarCameraTests
{
using namespace blendiny;
using namespace blendiny::View;
using eacp::Maths::nearlyEqual;
using Movement::Car;
using Movement::CarPose;
using Movement::CollisionWorld;
using Movement::DriverInput;
using World::Surface;

using Buildings = eacp::Vector<World::Building>;

constexpr auto pi = std::numbers::pi;
constexpr auto eastwards = pi / 2.0;
constexpr auto frameRates = {15, 60, 120};
constexpr auto allViews = {CarView::Chase, CarView::Driver, CarView::Hood};

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatX = 4000.0;

World::Ring rectangle(double west, double north, double east, double south)
{
    auto corner = [](double x, double z)
    { return World::PointXZ {(float) (flatX + x), (float) z}; };

    return {corner(west, north),
            corner(east, north),
            corner(east, south),
            corner(west, south)};
}

World::Building block(double west, double north, double east, double south)
{
    auto building = World::Building {};
    building.outline = rectangle(west, north, east, south);
    return building;
}

World::GroundLayer band(Surface surface, float west, float east)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = {{west, 0.f}, {east, 0.f}, {east, 160.f}, {west, 160.f}};
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

CollisionWorld worldOf(const eacp::Vector<World::GroundLayer>& ground,
                       const Buildings& buildings = {})
{
    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = ground;

    return {Movement::GroundLevels {eacp::Vector<World::Tile> {tile}},
            Movement::Footprints {{}, buildings},
            World::Terrain::embedded()};
}

CollisionWorld openWorld()
{
    return worldOf({band(Surface::Flags, 0.f, 160.f)});
}

// 2.6 m wide, open to the east and closed 40 m into the tile.
CollisionWorld alleyWorld()
{
    return worldOf({band(Surface::Flags, 0.f, 160.f)},
                   {block(20.0, 60.0, 100.0, 78.7),
                    block(20.0, 81.3, 100.0, 100.0),
                    block(20.0, 78.0, 40.0, 82.0)});
}

CarPose poseAt(double x, double z, double yaw)
{
    return {flatX + x, z, yaw};
}

Car carAt(double x, double z, double yaw, double speed = 0.0)
{
    return {.x = flatX + x, .z = z, .yaw = yaw, .speed = speed};
}

double distanceBetween(const Vec3& a, const Vec3& b)
{
    return eacp::Maths::length(a - b);
}

double turnBetween(double a, double b)
{
    return std::abs(std::remainder(a - b, 2.0 * pi));
}

double distanceOnPlan(const CameraPose& camera, const CarPose& car)
{
    return std::hypot(camera.position.x - car.x, camera.position.z - car.z);
}

bool isSamePose(const CameraPose& a, const CameraPose& b)
{
    return a.position == b.position && a.yaw == b.yaw && a.pitch == b.pitch
           && a.roll == b.roll && a.verticalFov == b.verticalFov;
}

bool isWithinReach(const CameraPose& camera, const CarPose& car)
{
    constexpr auto tolerance = 0.002;
    auto distance = distanceOnPlan(camera, car);

    return distance > 2.76 - tolerance && distance < 7.01 + tolerance;
}

float degreesOf(const CameraPose& camera)
{
    return eacp::Maths::degrees(camera.verticalFov);
}

bool seesDegrees(const CameraPose& camera, double degrees)
{
    return nearlyEqual(degreesOf(camera), (float) degrees, 0.001f);
}

struct Drive
{
    Drive(const CollisionWorld& worldToUse, const Car& start)
        : world(worldToUse)
        , car(start)
        , camera(world, start.pose())
    {
    }

    void advance(const DriverInput& input, int framesPerSecond, Vec2 look = {})
    {
        auto seconds = 1.0 / framesPerSecond;
        car.advance(input, {}, world, seconds);
        camera.update(world,
                      {.car = car.pose(),
                       .speed = car.speed,
                       .look = look,
                       .seconds = seconds});
        staysWithinReach =
            staysWithinReach && isWithinReach(camera.getPose(), car.pose());
    }

    void advanceFor(double seconds, const DriverInput& input, int framesPerSecond)
    {
        auto numFrames = std::lround(seconds * framesPerSecond);

        for (auto frame = 0L; frame < numFrames; ++frame)
            advance(input, framesPerSecond);
    }

    const CollisionWorld& world;
    Car car;
    CarCamera camera;
    bool staysWithinReach = true;
};

auto tBehind = test("CarCamera/chasesFromBehindAndAbove") = []
{
    auto world = openWorld();
    auto camera = CarCamera {world, poseAt(80.0, 80.0, eastwards)};
    auto& pose = camera.getPose();
    auto floor = world.floorHeight({(float) flatX + 80.f, 80.f});

    check(camera.getView() == CarView::Chase);
    check(nearlyEqual(pose.position.x, (float) (flatX + 80.0 - 6.45), 0.001f));
    check(nearlyEqual(pose.position.z, 80.f, 0.001f));
    check(nearlyEqual(pose.position.y, floor + 2.36f, 0.001f));
    check(nearlyEqual(pose.yaw, (float) eastwards));
    check(nearlyEqual(pose.pitch, (float) -std::atan2(1.58, 7.37), 0.0001f));
    check(nearlyEqual(pose.verticalFov, eacp::Maths::radians(54.f)));
};

// Samples lie 2.95 m behind the car and every 0.64 m from there. The camera stops
// 0.54 m before the first one inside the building.
auto tObstruction = test("CarCamera/stopsBeforeTheFirstSampleInsideAWall") = []
{
    auto world = alleyWorld();
    auto distanceWithWallAt = [&](double toWall)
    {
        auto car = poseAt(40.0 + toWall, 80.0, eastwards);
        return distanceOnPlan(CarCamera {world, car}.getPose(), car);
    };

    check(std::abs(distanceWithWallAt(8.0) - 6.45) < 0.002);
    check(std::abs(distanceWithWallAt(6.0) - 5.61) < 0.002);
    check(std::abs(distanceWithWallAt(5.0) - 4.97) < 0.002);
    check(std::abs(distanceWithWallAt(3.0) - 3.05) < 0.002);
    check(std::abs(distanceWithWallAt(2.9) - 2.76) < 0.002);
    check(std::abs(distanceWithWallAt(2.3) - 2.76) < 0.002);
};

auto tRaised = test("CarCamera/risesByWhatAWallTakesFromItsDistance") = []
{
    auto world = alleyWorld();
    auto car = poseAt(42.3, 80.0, eastwards);
    auto pose = CarCamera {world, car}.getPose();
    auto floor = world.floorHeight({(float) car.x, (float) car.z});
    auto height = 2.36 + 0.26 * (6.45 - 2.76);

    check(nearlyEqual(pose.position.y, (float) (floor + height), 0.001f));
    check(nearlyEqual(
        pose.pitch, (float) -std::atan2(height - 0.78, 2.76 + 0.92), 0.0001f));
};

auto tDeadEnd = test("CarCamera/keepsItsShortestDistanceWhileReversingToAWall") = []
{
    auto world = alleyWorld();

    for (auto framesPerSecond: frameRates)
    {
        auto drive = Drive {world, carAt(60.0, 80.0, eastwards)};
        drive.advanceFor(12.0, {.brake = 1.0}, framesPerSecond);

        auto distance = distanceOnPlan(drive.camera.getPose(), drive.car.pose());
        check(drive.car.x - (flatX + 40.0) < 2.4);
        check(drive.staysWithinReach);
        check(std::abs(distance - CarCamera::shortestDistance) < 0.002);
    }
};

auto tFieldOfView = test("CarCamera/seesMoreInANarrowWindowAndWhenFast") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 0.0);
    auto camera = CarCamera {world, car};

    auto degreesIn = [&](CarView view, double aspectRatio, double speed)
    {
        camera.setView(view);
        camera.setAspectRatio(aspectRatio);
        camera.update(world, {.car = car, .speed = speed, .seconds = 1.0 / 60.0});
        return degreesOf(camera.getPose());
    };

    auto isAbout = [](float degrees, double expected)
    { return nearlyEqual(degrees, (float) expected, 0.001f); };

    for (auto wide: {1.36, 16.0 / 9.0, 3.5})
    {
        check(isAbout(degreesIn(CarView::Chase, wide, 0.0), 54.0));
        check(isAbout(degreesIn(CarView::Chase, wide, 10.0), 55.8));
        check(isAbout(degreesIn(CarView::Chase, wide, -30.0), 57.0));
        check(isAbout(degreesIn(CarView::Driver, wide, 30.0), 65.0));
        check(isAbout(degreesIn(CarView::Hood, wide, 0.0), 66.0));
        check(isAbout(degreesIn(CarView::Hood, wide, 30.0), 69.0));
    }

    check(isAbout(degreesIn(CarView::Chase, 0.5, 0.0), 54.0 + 0.86 * 26.0));
    check(isAbout(degreesIn(CarView::Driver, 0.5, 0.0), 65.0 + 0.86 * 26.0));
    check(isAbout(degreesIn(CarView::Hood, 0.5, 30.0), 91.0));

    degreesIn(CarView::Chase, 2.0, 0.0);
    camera.setAspectRatio(1.0);
    check(seesDegrees(camera.getPose(), 54.0 + 0.36 * 26.0));
};

auto tZoom = test("CarCamera/zoomsWithinLimitsUntilTheViewChanges") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 0.0);
    auto camera = CarCamera {world, car};

    auto degreesAfter = [&](double wheelPixels)
    {
        camera.zoom(wheelPixels);
        camera.update(world, {.car = car, .seconds = 1.0 / 60.0});
        return (double) degreesOf(camera.getPose());
    };

    check(std::abs(degreesAfter(100.0) - 56.1) < 0.001);
    check(std::abs(degreesAfter(-200.0) - 51.9) < 0.001);
    check(std::abs(degreesAfter(1.0e5) - 73.0) < 0.001);
    check(std::abs(degreesAfter(-1.0e5) - 37.0) < 0.001);
    check(std::abs(degreesAfter(100.0) - 39.1) < 0.001);

    camera.showNextView();
    check(std::abs(degreesAfter(0.0) - 65.0) < 0.001);
    check(std::abs(degreesAfter(1.0e5) - 84.0) < 0.001);

    camera.snapTo(world, car);
    check(seesDegrees(camera.getPose(), 65.0));
};

auto tLookPerCount = test("CarCamera/looksFartherPerCountWhenItSeesMore") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 0.0);

    auto check100Counts = [&](CarView view, double wheelPixels, double degrees)
    {
        auto camera = CarCamera {world, car};
        camera.setView(view);
        camera.zoom(wheelPixels);
        camera.update(world, {.car = car, .seconds = 1.0 / 60.0});
        auto before = camera.getPose();

        camera.update(world,
                      {.car = car, .look = {100.f, 0.f}, .seconds = 1.0 / 60.0});
        auto turned = camera.getPose().yaw - before.yaw;
        check(nearlyEqual(turned, (float) (100.0 * degrees * 0.000039), 0.00001f));

        if (view == CarView::Chase)
            return;

        camera.update(world,
                      {.car = car, .look = {0.f, 100.f}, .seconds = 1.0 / 60.0});
        auto lowered = before.pitch - camera.getPose().pitch;
        check(nearlyEqual(lowered, turned, 0.00001f));
    };

    check100Counts(CarView::Chase, 0.0, 54.0);
    check100Counts(CarView::Driver, 0.0, 65.0);
    check100Counts(CarView::Hood, 0.0, 66.0);
    check100Counts(CarView::Chase, -500.0, 43.5);
    check100Counts(CarView::Driver, 500.0, 75.5);
};

auto tSoho = test("CarCamera/staysWithinReachAllOverSoho") = []
{
    auto archive = World::TileArchive::embedded();
    auto tiles = eacp::Vector<World::Tile> {};

    for (auto key: archive.keys())
        if (key.i >= -3 && key.i <= 2 && key.j >= -4 && key.j <= 1)
            tiles.add(archive.load(key));

    auto world = CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    auto random = std::mt19937 {15};
    auto choose = [&](double low, double high)
    { return low + (high - low) * (double) random() / (double) random.max(); };

    auto numDrives = 0;
    auto numShortened = 0;

    while (numDrives < 150)
    {
        auto start = Car {.x = choose(-300.0, 300.0),
                          .z = choose(-450.0, 200.0),
                          .yaw = choose(-pi, pi)};

        if (!Movement::canPlaceCar(world, start.pose()))
            continue;

        auto framesPerSecond = std::data(frameRates)[numDrives % 3];
        auto drive = Drive {world, start};
        ++numDrives;

        for (auto turn = 0; turn < 12; ++turn)
        {
            auto forwards = choose(0.0, 1.0) < 0.6;
            auto input = DriverInput {.throttle = forwards ? 1.0 : 0.0,
                                      .brake = forwards ? 0.0 : 1.0,
                                      .steering = choose(-1.0, 1.0)};
            auto look =
                turn % 4 == 0 ? Vec2 {(float) choose(-900.0, 900.0), 0.f} : Vec2 {};
            drive.advance(input, framesPerSecond, look);
            drive.advanceFor(1.5, input, framesPerSecond);

            if (distanceOnPlan(drive.camera.getPose(), drive.car.pose()) < 5.0)
                ++numShortened;
        }

        check(drive.staysWithinReach);
    }

    check(numShortened > 50);
};

struct Moment
{
    CarPose car;
    double speed = 0.0;
};

// Swerves along a road and speeds up and slows down on the way.
Moment swerveAt(double time)
{
    auto x = 20.0 + 9.0 * time + 1.5 * std::sin(time);
    auto z = 80.0 + 5.0 * std::sin(0.7 * time);
    auto alongX = 9.0 + 1.5 * std::cos(time);
    auto alongZ = 3.5 * std::cos(0.7 * time);

    return {poseAt(x, z, std::atan2(alongX, -alongZ)), std::hypot(alongX, alongZ)};
}

CarCamera cameraAfterSwerving(const CollisionWorld& world,
                              double seconds,
                              int framesPerSecond)
{
    auto camera = CarCamera {world, swerveAt(0.0).car};
    camera.setView(CarView::Chase);

    for (auto frame = 0; frame <= std::lround(seconds * framesPerSecond); ++frame)
    {
        auto moment = swerveAt((double) frame / framesPerSecond);
        camera.update(world,
                      {.car = moment.car,
                       .speed = moment.speed,
                       .seconds = 1.0 / framesPerSecond});
    }

    return camera;
}

auto tFrameRate = test("CarCamera/followsAlikeAtAnyFrameRate") = []
{
    // Past the building, the camera is still backing away from the car.
    auto passingABuilding = worldOf({band(Surface::Flags, 0.f, 160.f)},
                                    {block(30.0, 85.3, 60.0, 100.0)});

    for (auto& world: {openWorld(), passingABuilding})
        for (auto seconds = 1.0; seconds < 12.0; seconds += 1.0)
        {
            auto reference = cameraAfterSwerving(world, seconds, 960).getPose();

            for (auto framesPerSecond: frameRates)
            {
                auto pose =
                    cameraAfterSwerving(world, seconds, framesPerSecond).getPose();

                check(distanceBetween(pose.position, reference.position) < 0.05);
                check(turnBetween(pose.yaw, reference.yaw) < 0.005);
                check(turnBetween(pose.pitch, reference.pitch) < 0.005);
            }
        }
};

auto tRecovery = test("CarCamera/backsAwayAlikeAtAnyFrameRateAfterAWall") = []
{
    auto world = worldOf({band(Surface::Flags, 0.f, 160.f)},
                         {block(20.0, 82.0, 60.0, 100.0)});

    // Turned until the wall is behind it, then away again.
    auto yawAt = [](double time)
    { return eastwards - 0.8 * std::sin(std::min(time, 2.0) * pi / 2.0); };

    auto distancesAt = [&](int framesPerSecond)
    {
        auto camera = CarCamera {world, poseAt(50.0, 80.0, yawAt(0.0))};
        auto distances = eacp::Vector<double> {};

        for (auto frame = 1; frame <= 4 * framesPerSecond; ++frame)
        {
            auto car = poseAt(50.0, 80.0, yawAt((double) frame / framesPerSecond));
            camera.update(world, {.car = car, .seconds = 1.0 / framesPerSecond});

            if (frame % (framesPerSecond / 5) == 0)
                distances.add(distanceOnPlan(camera.getPose(), car));
        }

        return distances;
    };

    auto reference = distancesAt(960);
    check(std::ranges::min(reference) < 3.0);
    check(reference.back() > 6.4);

    for (auto framesPerSecond: frameRates)
    {
        auto distances = distancesAt(framesPerSecond);

        for (auto index = 0; index < reference.size(); ++index)
            check(std::abs(distances[index] - reference[index]) < 0.15);
    }
};

auto tSmooth = test("CarCamera/movesWithoutJerksOnOpenGround") = []
{
    auto world = openWorld();
    auto camera = CarCamera {world, swerveAt(0.0).car};
    auto previous = camera.getPose();
    auto fastest = 0.0;
    auto fastestTurn = 0.0;

    for (auto frame = 1; frame < 12 * 60; ++frame)
    {
        auto moment = swerveAt(frame / 60.0);
        camera.update(
            world,
            {.car = moment.car, .speed = moment.speed, .seconds = 1.0 / 60.0});

        auto pose = camera.getPose();
        fastest = std::max(fastest,
                           60.0 * distanceBetween(pose.position, previous.position));
        fastestTurn =
            std::max(fastestTurn, 60.0 * turnBetween(pose.yaw, previous.yaw));
        previous = pose;
    }

    check(fastest < 15.0);
    check(fastestTurn < 0.6);
};

auto tKerb = test("CarCamera/glidesOverAKerb") = []
{
    auto world = worldOf(
        {band(Surface::Asphalt, 0.f, 60.f), band(Surface::Flags, 60.f, 160.f)});

    for (auto view: allViews)
    {
        auto drive = Drive {world, carAt(40.0, 80.0, eastwards, 8.0)};
        drive.camera.setView(view);
        drive.advance({}, 120);

        auto start = drive.camera.getPose().position.y;
        auto highestStep = 0.f;

        for (auto frame = 0; frame < 6 * 120; ++frame)
        {
            auto before = drive.camera.getPose().position.y;
            drive.advance({.throttle = 0.5}, 120);
            auto step = drive.camera.getPose().position.y - before;
            highestStep = std::max(highestStep, std::abs(step));
        }

        check(drive.car.x > flatX + 75.0);
        check(drive.camera.getPose().position.y > start + 0.1f);
        check(highestStep < 0.03f);
    }
};

auto tTeleport = test("CarCamera/snapsAfterATeleport") = []
{
    auto world = alleyWorld();
    auto destination = poseAt(60.0, 80.0, -eastwards);

    for (auto view: allViews)
        for (auto framesPerSecond: frameRates)
        {
            auto drive = Drive {world, carAt(110.0, 20.0, 0.4)};
            drive.camera.setView(view);
            drive.advanceFor(2.0, {.throttle = 1.0}, framesPerSecond);
            drive.camera.update(
                world, {.car = destination, .seconds = 1.0 / framesPerSecond});

            auto fresh = CarCamera {world, destination};
            fresh.setView(view);
            fresh.update(world, {.car = destination});

            check(drive.camera.getView() == view);
            check(isSamePose(drive.camera.getPose(), fresh.getPose()));
        }
};

auto tSnapTo = test("CarCamera/snapsOnRequestWhenTheCarOnlyTurnedRound") = []
{
    auto world = openWorld();
    auto turned = poseAt(80.0, 80.0, -eastwards);
    auto camera = CarCamera {world, poseAt(80.0, 80.0, eastwards)};
    camera.snapTo(world, turned);

    check(isSamePose(camera.getPose(), CarCamera(world, turned).getPose()));
};

auto tViews = test("CarCamera/switchesBetweenTheThreeViews") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 0.0);
    auto floor = world.floorHeight({(float) flatX + 80.f, 80.f});
    auto camera = CarCamera {world, car};
    auto chase = camera.getPose();

    auto showNext = [&]
    {
        camera.showNextView();
        camera.update(world, {.car = car, .seconds = 1.0 / 60.0});
        return camera.getPose();
    };

    auto driver = showNext();
    check(camera.getView() == CarView::Driver);
    check(nearlyEqual(driver.position.x, (float) (flatX + 80.0 - 0.365), 0.001f));
    check(nearlyEqual(driver.position.y, floor + 1.126f, 0.001f));
    check(nearlyEqual(driver.position.z, 80.008f, 0.001f));
    check(nearlyEqual(driver.pitch, -0.16f, 0.0001f));
    check(nearlyEqual(driver.verticalFov, eacp::Maths::radians(65.f)));

    auto hood = showNext();
    check(camera.getView() == CarView::Hood);
    check(nearlyEqual(hood.position.x, (float) (flatX + 80.0), 0.001f));
    check(nearlyEqual(hood.position.y, floor + 1.188f, 0.001f));
    check(nearlyEqual(hood.position.z, 80.f - 0.906f, 0.001f));
    check(nearlyEqual(hood.pitch, -0.073f, 0.0001f));
    check(nearlyEqual(hood.verticalFov, eacp::Maths::radians(66.f)));

    check(isSamePose(showNext(), chase));
    check(camera.getView() == CarView::Chase);
};

auto tLook = test("CarCamera/looksAheadAgainAfterAWhile") = []
{
    auto world = openWorld();

    for (auto view: allViews)
        for (auto framesPerSecond: frameRates)
        {
            auto time = 0.0;
            auto camera = CarCamera {world, swerveAt(0.0).car};
            camera.setView(view);

            auto advance = [&](Vec2 look, double speed)
            {
                camera.update(world,
                              {.car = poseAt(80.0, 80.0, 0.0),
                               .speed = speed,
                               .look = look,
                               .seconds = 1.0 / framesPerSecond});
                time += 1.0 / framesPerSecond;
                return camera.getPose().yaw;
            };

            advance({}, 5.0);
            time = 0.0;
            auto turn = 200.f * degreesOf(camera.getPose()) * 0.000039f;
            check(nearlyEqual(advance({200.f, 0.f}, 5.0), turn, 0.001f));

            while (time < 1.4)
                check(nearlyEqual(advance({}, 5.0), turn, 0.001f));

            while (time < 1.46 + 1.0)
                advance({}, 5.0);

            auto expected = turn * std::exp(-3.65f);
            check(std::abs(camera.getPose().yaw - expected) < 0.01f);
            check(nearlyEqual(advance({200.f, 0.f}, 0.0), expected + turn, 0.01f));

            for (auto parked = 0; parked < 5 * framesPerSecond; ++parked)
                advance({}, 0.0);

            check(camera.getPose().yaw > turn);
        }
};

auto tLookBack = test("CarCamera/looksBackFromTheFrontWhileAsked") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 0.0);

    for (auto view: allViews)
    {
        auto camera = CarCamera {world, car};
        camera.setView(view);
        camera.update(world, {.car = car, .seconds = 1.0 / 60.0});
        auto ahead = camera.getPose();

        camera.update(world, {.car = car, .lookBack = true, .seconds = 1.0 / 60.0});
        check(turnBetween(camera.getPose().yaw, pi) < 0.0001);
        check(camera.getPose().position.z < 74.f);

        camera.update(world, {.car = car, .seconds = 1.0 / 60.0});
        check(isSamePose(camera.getPose(), ahead));
    }
};

auto tProjection = test("CarCamera/theCarIsInTheMiddleOfThePicture") = []
{
    auto world = openWorld();
    auto car = poseAt(80.0, 80.0, 2.0);
    auto camera = CarCamera {world, car};
    auto body =
        Vec3 {(float) car.x, camera.getPose().position.y - 1.6f, (float) car.z};
    auto onScreen = eacp::Maths::transformPoint(
        camera.getPose().getViewProjection(16.f / 9.f), body);

    check(std::abs(onScreen.x) < 0.001f);
    check(std::abs(onScreen.y) < 0.2f);
    check(onScreen.z > 0.f && onScreen.z < 1.f);
};

auto tRoll = test("CameraPose/positiveRollRaisesTheRightSide") = []
{
    auto pose = CameraPose {.yaw = 0.7f, .pitch = -0.2f, .roll = 0.1f};

    check(pose.getRight().y > 0.09f);
    check(pose.getUp().y > 0.9f);
    check(nearlyEqual(eacp::Maths::dot(pose.getRight(), pose.getUp()), 0.f));

    auto rightOfCentre = pose.getForward() * 10.f + pose.getRight();
    auto onScreen =
        eacp::Maths::transformPoint(pose.getViewProjection(1.f), rightOfCentre);
    check(onScreen.x > 0.f);
    check(nearlyEqual(onScreen.y, 0.f, 0.0001f));
};
} // namespace CarCameraTests
