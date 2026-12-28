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

bool isLensInsideBuilding(const CollisionWorld& world, const CameraPose& camera)
{
    constexpr auto lensRadius = 0.14;
    constexpr auto numDirections = 8;

    for (auto direction = 0; direction < numDirections; ++direction)
    {
        auto angle = 2.0 * pi * direction / numDirections;
        auto x = (float) (camera.position.x + lensRadius * std::sin(angle));
        auto z = (float) (camera.position.z + lensRadius * std::cos(angle));

        if (world.isInsideBuilding({x, z}))
            return true;
    }

    return world.isInsideBuilding({camera.position.x, camera.position.z});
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
        staysOutside =
            staysOutside && !isLensInsideBuilding(world, camera.getPose());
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
    bool staysOutside = true;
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

auto tAlley = test("CarCamera/staysOutOfTheWallsOfANarrowAlley") = []
{
    auto world = alleyWorld();

    for (auto framesPerSecond: frameRates)
        for (auto steering: {-1.0, -0.3, 0.0, 0.3, 1.0})
        {
            auto drivingIn = Drive {world, carAt(120.0, 80.0, -eastwards, 8.0)};
            drivingIn.advanceFor(
                8.0, {.throttle = 0.6, .steering = steering * 0.1}, framesPerSecond);
            drivingIn.advanceFor(
                8.0, {.brake = 1.0, .steering = steering}, framesPerSecond);
            check(drivingIn.staysOutside);

            auto reversingIn = Drive {world, carAt(110.0, 80.0, eastwards)};
            reversingIn.advanceFor(
                20.0, {.brake = 1.0, .steering = steering * 0.05}, framesPerSecond);
            reversingIn.advanceFor(
                6.0, {.throttle = 1.0, .steering = steering}, framesPerSecond);
            check(reversingIn.staysOutside);
        }
};

auto tDeadEnd = test("CarCamera/comesCloserWhileReversingToAWall") = []
{
    auto world = alleyWorld();

    for (auto framesPerSecond: frameRates)
    {
        auto drive = Drive {world, carAt(60.0, 80.0, eastwards)};
        auto farthestStep = 0.0;

        for (auto frame = 0; frame < 12 * framesPerSecond; ++frame)
        {
            auto before = drive.camera.getPose().position;
            drive.advance({.brake = 1.0}, framesPerSecond);
            auto after = drive.camera.getPose().position;
            farthestStep = std::max(farthestStep, distanceBetween(before, after));
        }

        auto toWall = drive.car.x - (flatX + 40.0);
        check(toWall < 2.4);
        check(drive.staysOutside);
        check(distanceOnPlan(drive.camera.getPose(), drive.car.pose()) < toWall);
        check(farthestStep < 1.5 * Car::maxReverseSpeed / framesPerSecond);
    }
};

auto tLookAround = test("CarCamera/staysOutsideWhileLookingAroundInTheAlley") = []
{
    auto world = alleyWorld();
    auto isOutside = true;

    for (auto x = 42.3; x < 110.0; x += 1.7)
    {
        auto camera = CarCamera {world, poseAt(x, 80.0, eastwards)};

        for (auto turn = 0; turn < 200; ++turn)
        {
            auto pitching = turn % 40 < 20 ? 25.f : -25.f;
            camera.update(world,
                          {.car = poseAt(x, 80.0, eastwards),
                           .look = {31.f, pitching},
                           .seconds = 1.0 / 60.0});
            isOutside = isOutside && !isLensInsideBuilding(world, camera.getPose());
        }
    }

    check(isOutside);
};

auto tSoho = test("CarCamera/staysOutOfBuildingsAllOverSoho") = []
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

        check(drive.staysOutside);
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
            check(nearlyEqual(advance({200.f, 0.f}, 5.0), 0.44f, 0.001f));

            while (time < 1.4)
                check(nearlyEqual(advance({}, 5.0), 0.44f, 0.001f));

            while (time < 1.46 + 1.0)
                advance({}, 5.0);

            auto expected = 0.44 * std::exp(-3.65);
            check(std::abs(camera.getPose().yaw - expected) < 0.01);
            check(nearlyEqual(
                advance({200.f, 0.f}, 0.0), (float) expected + 0.44f, 0.01f));

            for (auto parked = 0; parked < 5 * framesPerSecond; ++parked)
                advance({}, 0.0);

            check(camera.getPose().yaw > 0.44f);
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
