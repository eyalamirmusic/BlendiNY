#include <blendiny/Movement/CarContact.h>
#include <blendiny/View/Driver.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>

using namespace nano;

namespace DriverTests
{
using namespace blendiny;
using Movement::CollisionWorld;
using Movement::PickupStreets;
using View::CarView;
using View::Driver;
using View::DriverControls;
using View::FlyingCamera;
using View::Player;
using View::PlayerInput;
using View::Vec3;
using World::PointXZ;

constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto downtown = std::numbers::pi_v<float>;

constexpr auto amsterdamAvenuePavement = PointXZ {-2388.5f, -13355.f};
constexpr auto greeneStreetStart = PointXZ {-0.15f, -73.2f};
constexpr auto centralParkLawn = PointXZ {-1100.f, -6425.f};

constexpr auto seatKey = DriverControls {.getInOrOut = true};

struct Place
{
    std::shared_ptr<const CollisionWorld> world;
    std::shared_ptr<const PickupStreets> streets;
};

const Place& city()
{
    static const auto shared = []
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        auto plan = World::CityPlan::embedded();

        return Place {std::make_shared<const CollisionWorld>(
                          CollisionWorld::ofCity(tiles, plan)),
                      std::make_shared<const PickupStreets>(tiles)};
    }();

    return shared;
}

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

// East of the terrain's grid, where its height is 0.
constexpr auto alleyMiddle = PointXZ {4080.f, 80.f};

constexpr auto openStreetMiddle = alleyMiddle.x;

Place streetBetween(const eacp::Vector<World::Building>& buildings)
{
    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = rectangle({74.f, 0.f}, {86.f, 160.f});
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto street = World::StreetSegment {};
    street.start = {alleyMiddle.x, 155.f};
    street.end = {alleyMiddle.x, 5.f};
    street.halfWidth = 6.f;
    street.direction = World::TravelDirection::StartToEnd;

    auto tile = World::Tile {};
    tile.key = {25, 0};
    tile.ground = {road};
    tile.streets = {street};

    auto tiles = eacp::Vector<World::Tile> {tile};

    return {
        std::make_shared<const CollisionWorld>(Movement::GroundLevels {tiles},
                                               Movement::Footprints {{}, buildings},
                                               World::Terrain::embedded()),
        std::make_shared<const PickupStreets>(tiles)};
}

Place openStreet()
{
    return streetBetween({});
}

// A street with a building against each side of the car.
Place alley()
{
    auto west = World::Building {};
    west.outline =
        rectangle({alleyMiddle.x - 20.f, 0.f}, {alleyMiddle.x - 1.1f, 160.f});
    auto east = World::Building {};
    east.outline =
        rectangle({alleyMiddle.x + 1.1f, 0.f}, {alleyMiddle.x + 20.f, 160.f});

    return streetBetween({west, east});
}

// Plays frames the way the app does.
struct Trip
{
    Trip(const Place& place, PointXZ start, float yaw)
        : world(place.world)
    {
        auto camera = FlyingCamera {};
        camera.setPosition({start.x, 50.f, start.z});
        camera.setDirection(yaw, 0.f);

        player.flyFrom(camera);
        player.setWorld(place.world);
        player.walk();
        driver.setWorld(place.world, place.streets);
    }

    void frame(DriverControls controls,
               PlayerInput walking = {},
               double seconds = frameSeconds)
    {
        controls.seconds = seconds;
        walking.seconds = (float) seconds;
        driver.update(player, controls);

        if (!driver.isDriving())
            player.update(walking);
    }

    void frames(int count, const DriverControls& controls, PlayerInput walking = {})
    {
        for (auto index = 0; index < count; ++index)
            frame(controls, walking);
    }

    int framesUntilOut(const DriverControls& controls, PlayerInput walking = {})
    {
        auto count = 0;

        for (; driver.isDriving() && count < 600; ++count)
            frame(controls, walking);

        return count;
    }

    const Movement::Car& car() const { return *driver.getCar(); }

    PointXZ feet() const
    {
        auto& eye = player.getCamera().getPosition();
        return {eye.x, eye.z};
    }

    double distanceToCar() const
    {
        return std::hypot(feet().x - car().x, feet().z - car().z);
    }

    std::shared_ptr<const CollisionWorld> world;
    Player player;
    Driver driver;
};

Trip onAmsterdamAvenue(float yaw = 0.f)
{
    return {city(), amsterdamAvenuePavement, yaw};
}

bool isFinite(const View::CameraPose& pose)
{
    return std::isfinite(pose.position.x) && std::isfinite(pose.position.y)
           && std::isfinite(pose.position.z) && std::isfinite(pose.yaw)
           && std::isfinite(pose.pitch);
}

auto tWholeTrip = test("Driver/drivesDownAnAvenueFromAPavementAndWalksOn") = []
{
    auto trip = onAmsterdamAvenue(downtown);
    check(trip.player.isWalking());
    check(!trip.world->isRoad(trip.feet()));

    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return;

    auto start = trip.car().pose();
    check(trip.world->isRoad(trip.car().position()));

    trip.frames(480, {.pedals = 1.0});
    check(trip.car().speed > 15.0);
    check(trip.car().z > start.z + 60.0);
    check(Movement::canPlaceCar(*trip.world, trip.car().pose()));

    trip.frames(240, {.handbrake = true});
    check(Movement::canLeave(trip.car()));
    check(trip.driver.isDriving());

    trip.frame(seatKey);
    check(!trip.driver.isDriving());
    check(trip.player.isWalking());
    check(trip.distanceToCar() > 1.35 && trip.distanceToCar() < 15.0);

    auto wayOut = trip.feet();
    auto floor = trip.world->floorHeight(wayOut);
    check(trip.world->canStand(wayOut, floor));
    check(trip.driver.isCarVisible());

    // Away from the car, which the player gets out facing.
    trip.frames(120, {}, {.move = {0.f, 0.f, -1.f}});
    auto walked = trip.feet();
    check(std::hypot(walked.x - wayOut.x, walked.z - wayOut.z) > 1.f);
};

auto tSoho = test("Driver/hitsAWallNearTheAppsStartAndWalksAway") = []
{
    auto trip = Trip {city(), greeneStreetStart, 0.f};
    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return;

    check(trip.distanceToCar() < 10.0);

    auto fastest = 0.0;

    auto drive = [&](int count, const DriverControls& controls)
    {
        for (auto index = 0; index < count; ++index)
        {
            trip.frame(controls);
            fastest = std::max(fastest, trip.car().speed);
            check(Movement::canPlaceCar(*trip.world, trip.car().pose()));
        }
    };

    drive(180, {.pedals = 1.0});
    check(fastest > 10.0);
    check(!trip.car().lastHit);

    drive(180, {.pedals = 1.0, .steering = 1.0});
    check(trip.car().lastHit.has_value());

    auto stuck = trip.car().pose();
    drive(90, {.pedals = -1.0});
    check(trip.car().speed < -1.0);
    check(std::hypot(trip.car().x - stuck.x, trip.car().z - stuck.z) > 1.0);

    drive(180, {.handbrake = true});
    check(Movement::canLeave(trip.car()));

    trip.frame(seatKey);
    check(!trip.driver.isDriving());
    check(trip.player.isWalking());
    check(trip.world->canStand(trip.feet(), trip.world->floorHeight(trip.feet())));
};

auto tStopsFirst = test("Driver/brakesToAStopBeforeGettingOut") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frames(240, {.pedals = 1.0});
    check(trip.car().speed > 10.0);

    trip.frame({.pedals = 1.0, .getInOrOut = true});
    check(trip.driver.isDriving());

    auto numFrames = trip.framesUntilOut({.pedals = 1.0});
    check(numFrames > 30 && numFrames < 200);
    check(trip.player.isWalking());
    check(Movement::canLeave(trip.car()));
};

auto tNoJump = test("Driver/theHeldHandbrakeDoesNotBecomeAJump") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frame({.handbrake = true, .getInOrOut = true}, {.jump = true});
    check(!trip.driver.isDriving());

    auto standing = trip.player.getCamera().getPosition().y;
    trip.frames(12, {}, {.jump = true});
    check(std::abs(trip.player.getCamera().getPosition().y - standing) < 0.01f);

    trip.frame({});
    trip.frames(12, {}, {.jump = true});
    check(trip.player.getCamera().getPosition().y > standing + 0.3f);
};

auto tNoLane = test("Driver/staysOnFootWhereNoLaneIsNear") = []
{
    auto trip = Trip {city(), centralParkLawn, 0.f};
    check(trip.player.isWalking());

    trip.frame(seatKey);
    check(!trip.driver.isDriving());
    check(trip.driver.getCar() == nullptr);
    check(!trip.driver.isCarVisible());

    auto start = trip.feet();
    trip.frames(60, {}, {.move = {0.f, 0.f, 1.f}});
    check(trip.feet().z < start.z - 1.f);
};

auto tNotLoaded = test("Driver/nobodyGetsInBeforeTheCityIsLoaded") = []
{
    auto player = Player {};
    auto driver = Driver {};
    driver.update(player, seatKey);
    check(!driver.isDriving());
};

auto tFromTheAir = test("Driver/getsInFromTheAirAndOutOnFoot") = []
{
    auto trip = onAmsterdamAvenue();
    trip.player.fly();
    trip.frames(90, {});
    check(trip.player.getCamera().getPosition().y > 100.f);

    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return;

    check(trip.world->isRoad(trip.car().position()));
    check(trip.distanceToCar() < Movement::PickupStreets::reachFromTheAir);

    trip.frame(seatKey);
    check(!trip.driver.isDriving());
    check(trip.player.isWalking());
    check(trip.distanceToCar() < 15.0);
    check(std::abs(trip.player.getCamera().getVerticalFov()
                   - eacp::Maths::radians(67.f))
          < 0.001f);
};

auto tTakesOff = test("Driver/takesOffFromAMovingCarAndTakesItAway") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frames(240, {.pedals = 1.0});
    trip.frame({.getInOrOut = true});
    check(trip.driver.isDriving() && trip.car().speed > 10.0);

    auto car = trip.car().position();
    auto view = trip.driver.getPose(trip.player);
    trip.driver.takeOff(trip.player);

    auto& camera = trip.player.getCamera();
    auto ground = trip.world->getTerrain().heightAt(car);
    check(!trip.driver.isDriving() && !trip.player.isWalking());
    check(trip.driver.getCar() == nullptr && !trip.driver.isCarVisible());
    check(trip.driver.getPushedBodies().empty());
    check(camera.getPosition().x == car.x && camera.getPosition().z == car.z);
    check(camera.getPosition().y == std::max(view.position.y + 8.f, ground + 11.f));
    check(std::abs(std::remainder(camera.getYaw() - view.yaw, 2.f * downtown))
          < 0.001f);
    check(std::abs(camera.getPitch() + 0.38f) < 0.001f);
    check(std::abs(camera.getVerticalFov() - eacp::Maths::radians(70.f)) < 0.001f);

    auto height = camera.getPosition().y;
    trip.frames(60, {});
    check(camera.getPosition().y == height);

    trip.frame(seatKey);
    check(trip.driver.isDriving());
    trip.frames(30, {});
    check(trip.driver.isDriving() && trip.car().speed == 0.0);
};

auto tParkedAtTakeOff = test("Driver/takingOffOnFootTakesTheParkedCarAway") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frame(seatKey);
    check(trip.driver.getCar() != nullptr);

    trip.player.fly();
    trip.frame({});
    check(trip.driver.getCar() == nullptr);
};

auto tReturns = test("Driver/returnsToTheParkedCarWithItsView") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frame({.showNextView = true});
    trip.frame({.showNextView = true});
    auto hood = trip.driver.getPose(trip.player);
    trip.frame(seatKey);
    check(!trip.driver.isDriving());

    auto parked = trip.car().pose();
    trip.frames(60, {}, {.move = {0.f, 0.f, -1.f}});
    trip.frame(seatKey);

    check(trip.driver.isDriving());
    check(trip.car().x == parked.x && trip.car().z == parked.z);

    auto again = trip.driver.getPose(trip.player);
    check(std::abs(again.position.x - hood.position.x) < 0.01f);
    check(std::abs(again.position.y - hood.position.y) < 0.01f);
    check(std::abs(again.position.z - hood.position.z) < 0.01f);
};

auto tTakenAway = test("Driver/aParkedCarIsTakenAwayOncePlayerIsFar") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frame(seatKey);
    check(trip.driver.getCar() != nullptr);

    auto camera = trip.player.getCamera();
    auto far = camera.getPosition();
    far.z += (float) Driver::parkedCarReach + 20.f;
    camera.setPosition(far);
    trip.player.flyFrom(camera);
    trip.player.walk();
    check(trip.player.isWalking());
    trip.frame({});

    check(trip.driver.getCar() == nullptr);
};

auto tAlley = test("Driver/aCarLeftFromInsideIsTakenAway") = []
{
    auto trip = Trip {alley(), alleyMiddle, 0.f};
    trip.frame(seatKey);
    check(trip.driver.isDriving());

    trip.frame(seatKey);
    check(!trip.driver.isDriving());
    check(trip.player.isWalking());
    check(trip.driver.getCar() == nullptr);

    auto wayOut = trip.feet();
    trip.frames(60, {}, {.move = {0.f, 0.f, 1.f}});
    check(std::abs(trip.feet().z - wayOut.z) > 2.f);
};

auto tViews = test("Driver/theCarIsHiddenOnlyInTheDriversView") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    check(trip.driver.isCarVisible());

    trip.frame({.showNextView = true});
    check(!trip.driver.isCarVisible());

    trip.frame({.lookBack = true});
    check(trip.driver.isCarVisible());

    trip.frame({});
    check(!trip.driver.isCarVisible());

    trip.frame(seatKey);
    check(trip.driver.isCarVisible());
};

auto tSteering = test("Driver/steersTheWayTheKeysPoint") = []
{
    for (auto side: {-1.0, 1.0})
    {
        auto trip = onAmsterdamAvenue();
        trip.frame(seatKey);
        auto yaw = trip.car().yaw;
        trip.frames(60, {.pedals = 1.0, .steering = side});
        check((trip.car().yaw - yaw) * side > 0.05);
    }
};

double yawAfterATapOfTheWheel(const DriverControls& afterwards)
{
    auto trip = Trip {openStreet(), {openStreetMiddle, 140.f}, 0.f};
    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return 0.0;

    trip.frames(90, {.pedals = 1.0});
    trip.frames(6, {.steering = 1.0});
    trip.frames(12, {.steering = 0.001});
    check(trip.car().yaw > 0.01 && trip.car().yaw < 0.067);

    trip.frames(90, afterwards);
    check(trip.car().speed > 2.0);
    return trip.car().yaw;
}

auto tStreetHelp = test("Driver/straightensAlongTheStreetOnlyWithoutSteering") = []
{
    check(std::abs(yawAfterATapOfTheWheel({})) < 0.002);
    check(yawAfterATapOfTheWheel({.steering = 0.001}) > 0.01);
};

double brakingOnAWetStreet(PointXZ start)
{
    auto trip = Trip {city(), start, 0.f};
    trip.driver.setWeather(1.0, 0.0);
    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return 0.0;

    trip.frames(90, {.pedals = 1.0});
    auto speed = trip.car().speed;
    check(speed > 3.0);

    trip.frame({.pedals = -1.0});
    return (speed - trip.car().speed) / frameSeconds;
}

auto tWetStone = test("Driver/wetSohoIsMoreSlipperyThanOtherWetStreets") = []
{
    check(std::abs(brakingOnAWetStreet(greeneStreetStart) - 7.9 * 0.828) < 0.001);
    check(std::abs(brakingOnAWetStreet(amsterdamAvenuePavement) - 7.9 * 0.876)
          < 0.001);
};

auto tFocusLoss = test("Driver/losingTheKeysLetsTheCarRollToAStop") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frames(180, {.pedals = 1.0});
    auto speed = trip.car().speed;

    trip.frames(60, {});
    check(trip.driver.isDriving());
    check(trip.car().speed > 0.0 && trip.car().speed < speed);

    trip.frames(1200, {});
    check(trip.car().speed == 0.0);
    check(isFinite(trip.driver.getPose(trip.player)));
};

auto tLongFrame = test("Driver/aLongFrameDoesNotCarryTheCarFar") = []
{
    auto trip = onAmsterdamAvenue();
    trip.frame(seatKey);
    trip.frames(300, {.pedals = 1.0});

    for (auto seconds: {60.0, 0.0, -1.0})
    {
        auto before = trip.car().pose();
        trip.frame({.pedals = 1.0}, {}, seconds);
        auto after = trip.car().pose();

        check(std::hypot(after.x - before.x, after.z - before.z)
              <= Movement::Car::maxSpeed * Player::longestFrame);
        check(Movement::canPlaceCar(*trip.world, after));
        check(isFinite(trip.driver.getPose(trip.player)));
    }
};
} // namespace DriverTests
