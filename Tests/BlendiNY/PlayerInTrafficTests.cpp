#include "PlayerTrip.h"
#include "TestStreets.h"

#include <blendiny/Traffic/SignalPhase.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <initializer_list>
#include <random>

using namespace nano;

namespace PlayerInTrafficTests
{
// Two lanes in a row lead uptown, with a signal at z = 400. East of the terrain's
// grid, where its height is 0.
constexpr auto laneX = 4080.f;
constexpr auto laneStart = 800.f;
constexpr auto signalZ = 400.f;
constexpr auto laneEnd = 250.f;

World::StreetSegment streetOfTheLane()
{
    return oneWayStreet({laneX, laneStart}, {laneX, laneEnd});
}

using Ground = eacp::Vector<World::GroundLayer>;

std::shared_ptr<const LoadedCity> cityWith(const World::StreetSegment& street,
                                           const Ground& ground = {
                                               asphalt({0.f, 0.f}, {160.f, 160.f})})
{
    auto tiles = eacp::Vector<World::Tile> {};

    for (auto row = 0; row < 5; ++row)
    {
        auto& tile = tiles.create();
        tile.key = {25, row};
        tile.ground = ground;
    }

    auto before = World::TrafficLane {};
    before.id = 1;
    before.next = 2;
    before.node = 1;
    before.hasSignal = true;
    before.stopDistance = 9.f;
    before.speed = 7.8f;
    before.path = {{laneX, laneStart}, {laneX, signalZ}};

    auto after = World::TrafficLane {};
    after.id = 2;
    after.speed = 7.8f;
    after.path = {{laneX, signalZ}, {laneX, laneEnd}};

    tiles[3].trafficLanes = {before};
    tiles[2].trafficLanes = {after};
    tiles.front().streets = {street};

    return std::make_shared<const LoadedCity>(tiles,
                                              World::Soho::embedded(),
                                              eacp::Vector<World::Building> {},
                                              World::CurbFleet {});
}

DriverControls keepingSpeed(const Movement::Car& car, double speed)
{
    return {.pedals = car.speed < speed ? 1.0 : 0.0};
}

const Body* findCar(const CityTraffic& traffic, int id)
{
    auto found = std::ranges::find(traffic.getBodies(), id, &Body::id);
    return found != traffic.getBodies().end() ? &*found : nullptr;
}

// From just after a hit until the car stands still, with the brake on.
void checkPushesOneAway(Trip& trip, double speedBefore)
{
    auto id = *trip.car().lastHit->bodyId;
    auto start = findCar(trip.traffic, id)->pose;
    auto speed = speedOf(trip.car());
    check(speed < 0.75 * speedBefore);
    check(speedOf(*findCar(trip.traffic, id)) > 0.35 * speedBefore);

    auto mostStruck = 0;
    auto fastest = 0.0;

    for (auto frame = 0; frame < 180; ++frame)
    {
        trip.frame({.handbrake = true});
        mostStruck = std::max(mostStruck, trip.traffic.struckCarCount());
        fastest = std::max(fastest, speedOf(trip.car()));
    }

    auto* pushed = findCar(trip.traffic, id);
    check(pushed != nullptr);

    if (pushed == nullptr)
        return;

    auto metres = std::hypot(pushed->pose.x - start.x, pushed->pose.z - start.z);
    eacp::LOG("Hit at ",
              speedBefore,
              " m/s, left with ",
              speed,
              " and pushed ",
              mostStruck,
              " cars, the first one ",
              metres,
              " m");
    check(mostStruck > 0);
    check(metres > 0.2);
    check(fastest <= speed + 0.1);
    check(speedOf(trip.car()) == 0.0);
    check(trip.deepestOverlap == 0.0);
}

// Returns the speed just before the hit.
double driveIntoTraffic(Trip& trip, double wantedSpeed)
{
    auto speed = 0.0;

    for (auto count = 0; count < 1200 && !trip.hasHitTraffic(); ++count)
    {
        speed = trip.car().speed;
        trip.frame(keepingSpeed(trip.car(), wantedSpeed));
    }

    check(trip.hasHitTraffic());
    check(speed > wantedSpeed - 0.5);
    return speed;
}

constexpr auto behindTheQueue = PointXZ {laneX + 7.f, 490.f};

// The player ends up in a car behind three others at the red light.
void getInBehindAQueue(Trip& trip)
{
    auto isWaiting = [](const Body& body)
    { return speedOf(body) == 0.0 && body.pose.z > signalZ && body.pose.z < 460.0; };

    auto numWaiting = [&]
    { return std::ranges::count_if(trip.traffic.getBodies(), isWaiting); };

    for (auto frame = 0; frame < 18000 && numWaiting() < 3; ++frame)
        trip.frame();

    check(numWaiting() == 3);
    trip.frame(seatKey);
    check(trip.driver.isDriving());
}

auto tQueue = test("PlayerInTraffic/theBackOfAQueueIsPushedAndDrivesOn") = []
{
    for (auto speed: {5.0, 15.0})
    {
        auto trip = Trip {cityWith(streetOfTheLane()), behindTheQueue};
        getInBehindAQueue(trip);

        if (!trip.driver.isDriving())
            return;

        auto speedBefore = driveIntoTraffic(trip, speed);
        checkPushesOneAway(trip, speedBefore);

        trip.run(100.0, {.handbrake = true});
        check(trip.traffic.struckCarCount() == 0);
        check(trip.deepestOverlap == 0.0);
    }
};

auto tRepeats = test("PlayerInTraffic/theSameHitsEndTheSameWay") = []
{
    auto drive = []
    {
        auto trip = Trip {cityWith(streetOfTheLane()), behindTheQueue};
        getInBehindAQueue(trip);
        driveIntoTraffic(trip, 15.0);
        trip.run(2.0, {.pedals = 1.0, .steering = 0.3});
        check(trip.traffic.struckCarCount() > 1);
        return eacp::Vector<Body> {trip.traffic.getBodies()};
    };

    check(std::ranges::equal(drive(),
                             drive(),
                             [](const Body& a, const Body& b)
                             {
                                 return a.id == b.id && a.pose.x == b.pose.x
                                        && a.pose.z == b.pose.z
                                        && a.pose.yaw == b.pose.yaw;
                             }));
};

auto tReturn = test("PlayerInTraffic/aStruckCarReturnsToItsLane") = []
{
    auto random = std::minstd_rand {4};
    auto any = std::uniform_real_distribution {-1.0, 1.0};
    auto slowest = 0.0;
    auto deepest = 0.0;
    auto place = cityWith(streetOfTheLane());

    for (auto count = 0; count < 30; ++count)
    {
        auto traffic = CityTraffic {};
        auto viewer = Traffic::Viewer {.position = {laneX + 30.f, 330.f}};
        traffic.start(place);

        auto findFree = [&]
        {
            return std::ranges::find_if(traffic.getBodies(),
                                        [](const Body& body)
                                        {
                                            return body.pose.z < signalZ - 20.f
                                                   && body.pose.z > signalZ - 50.f
                                                   && speedOf(body) > 5.0;
                                        });
        };

        for (auto frame = 0; frame < 9000; ++frame)
        {
            traffic.update(viewer, frameSeconds);

            if (findFree() != traffic.getBodies().end())
                break;
        }

        auto hit = *findFree();
        hit.velocity.x += 5.0 * any(random);
        hit.velocity.z += 3.0 * any(random);
        hit.spin = 2.0 * any(random);
        traffic.strike(std::span {&hit, 1});
        check(traffic.struckCarCount() == 1);

        auto seconds = 0.0;

        while (traffic.struckCarCount() > 0 && seconds < 30.0)
        {
            auto before = *findCar(traffic, hit.id);
            traffic.update(viewer, frameSeconds);
            seconds += frameSeconds;
            deepest = std::max(deepest, deepestOverlapInTraffic(traffic));

            if (auto* after = findCar(traffic, hit.id))
            {
                auto moved = std::hypot(after->pose.x - before.pose.x,
                                        after->pose.z - before.pose.z);
                check(moved < (speedOf(before) + 0.5) * frameSeconds + 0.03);
            }
        }

        for (auto frame = 0; frame < 5; ++frame)
        {
            auto* now = findCar(traffic, hit.id);

            if (now == nullptr)
                break;

            auto before = *now;
            traffic.update(viewer, frameSeconds);

            if (auto* after = findCar(traffic, hit.id))
            {
                auto moved = std::hypot(after->pose.x - before.pose.x,
                                        after->pose.z - before.pose.z);
                check(std::abs(moved - speedOf(*after) * frameSeconds) < 0.05);
            }
        }

        slowest = std::max(slowest, seconds);
    }

    eacp::LOG("In its lane again after at most ", slowest, " s, overlap ", deepest);
    check(slowest < 10.0);
    check(deepest < 0.03);
};

constexpr auto besideTheLane = Traffic::Viewer {.position = {laneX + 30.f, 330.f}};

// Plays until a car on the lane passes the test. Null when none does in five minutes.
template <typename Predicate>
const Body* waitForCar(CityTraffic& traffic, Predicate&& isWanted)
{
    for (auto frame = 0; frame < 18000; ++frame)
    {
        traffic.update(besideTheLane, frameSeconds);
        auto found = std::ranges::find_if(traffic.getBodies(), isWanted);

        if (found != traffic.getBodies().end())
            return &*found;
    }

    return nullptr;
}

auto tPushedOverLine =
    test("PlayerInTraffic/aCarPushedOverTheLineWaitsForGreen") = []
{
    constexpr auto line = signalZ + 9.0;
    constexpr auto secondsToWatch = 10.0;

    auto traffic = CityTraffic {};
    traffic.start(cityWith(streetOfTheLane()));

    auto isRedIn = [&](double seconds)
    {
        auto phase =
            Traffic::signalPhaseAt(traffic.getClock().getSeconds() + seconds);
        return Traffic::lightFor(Traffic::StreetAxis::Uptown, phase)
               == Traffic::SignalLight::Red;
    };

    auto isFirstAtRed = [&](const Body& body)
    {
        auto metresToLine = body.pose.z - body.halfLength - line;
        return speedOf(body) == 0.0 && std::abs(metresToLine) < 0.5 && isRedIn(0.0)
               && isRedIn(secondsToWatch);
    };

    auto* first = waitForCar(traffic, isFirstAtRed);
    check(first != nullptr);

    if (first == nullptr)
        return;

    auto pushed = *first;
    pushed.pose.z = line + pushed.halfLength - 0.4;
    pushed.velocity.z = -0.31;
    traffic.strike(std::span {&pushed, 1});
    check(traffic.struckCarCount() == 1);

    for (auto frame = 0; frame < secondsToWatch / frameSeconds; ++frame)
    {
        traffic.update(besideTheLane, frameSeconds);
        check(findCar(traffic, pushed.id)->pose.z > pushed.pose.z - 0.1);
    }

    for (auto frame = 0; frame < 3600; ++frame)
        traffic.update(besideTheLane, frameSeconds);

    check(traffic.struckCarCount() == 0);

    auto* later = findCar(traffic, pushed.id);
    check(later == nullptr || later->pose.z < signalZ);
};

auto tMovedAside = test("PlayerInTraffic/aCarMovedWithoutAKnockStaysThere") = []
{
    auto traffic = CityTraffic {};
    traffic.start(cityWith(streetOfTheLane()));
    auto* standing =
        waitForCar(traffic, [](const Body& body) { return speedOf(body) == 0.0; });
    check(standing != nullptr);

    if (standing == nullptr)
        return;

    auto moved = *standing;
    moved.pose.x += 0.005;
    traffic.strike(std::span {&moved, 1});
    check(findCar(traffic, moved.id)->pose.x == moved.pose.x);
    traffic.update(besideTheLane, frameSeconds);
    check(findCar(traffic, moved.id)->pose.x == moved.pose.x);
};

// A pocket of road that nothing can leave lies east of the lane's.
auto tStuck = test("PlayerInTraffic/aCarThatCannotReturnGoesOnceUnseen") = []
{
    auto place = cityWith(streetOfTheLane(),
                          {asphalt({0.f, 0.f}, {100.f, 160.f}),
                           asphalt({104.f, 20.f}, {110.f, 32.f})});
    auto traffic = CityTraffic {};
    traffic.start(place);

    auto* driving = waitForCar(traffic,
                               [](const Body& body)
                               {
                                   return body.pose.z < 350.0 && body.pose.z > 345.0
                                          && speedOf(body) > 5.0;
                               });
    check(driving != nullptr);

    if (driving == nullptr)
        return;

    auto knocked = *driving;
    knocked.pose = {.x = 4107.0, .z = 346.0};
    knocked.velocity = {1.0, 0.0};
    traffic.strike(std::span {&knocked, 1});

    auto sightFrom = [](float metresUptown)
    {
        auto camera = View::CameraPose {};
        camera.position = {laneX, 2.f, 346.f - metresUptown};
        return Sight {camera, 1.f};
    };

    auto update = [&](double seconds, const Sight& sight)
    {
        for (auto count = std::lround(seconds / frameSeconds); count > 0; --count)
        {
            traffic.putBackParkedCars(sight);
            traffic.update(besideTheLane, frameSeconds);
        }
    };

    auto nearby = sightFrom(50.f);
    auto farAway = sightFrom(5000.f);
    update(10.0, farAway);
    check(findCar(traffic, knocked.id) != nullptr);
    update(30.0, nearby);
    check(findCar(traffic, knocked.id) != nullptr);
    check(traffic.struckCarCount() == 1);
    update(0.1, farAway);
    check(findCar(traffic, knocked.id) == nullptr);
    check(traffic.struckCarCount() == 0);
};

auto tUntouched = test("PlayerInTraffic/trafficThatNothingHitsIsUnchanged") = []
{
    auto& graph = city()->getRoadGraph();
    auto alone = Traffic::Traffic {graph, city()->getWorld().getTerrain()};
    auto traffic = CityTraffic {};
    traffic.start(city());
    auto viewer = Traffic::Viewer {.position = {-237.f, -3870.f}, .eyeHeight = 90.f};

    for (auto frame = 0; frame < 1800; ++frame)
    {
        traffic.update(viewer, frameSeconds);
        alone.update(viewer, traffic.getClock().getSeconds(), frameSeconds);
    }

    auto expected = bodiesOf(alone);
    check(expected.size() > 20);
    check(std::ranges::equal(
        traffic.getBodies(),
        expected,
        [](const Body& a, const Body& b)
        { return a.id == b.id && a.pose.x == b.pose.x && a.pose.z == b.pose.z; }));
};

auto tSide = test("PlayerInTraffic/theSideOfACarIsPushedAway") = []
{
    auto trip = Trip {cityWith(oneWayStreet({4010.f, 425.f}, {4150.f, 425.f})),
                      {4040.f, 431.f}};
    trip.run(20.0);
    trip.frame(seatKey);
    check(trip.driver.isDriving());

    if (!trip.driver.isDriving())
        return;

    auto speedBefore = driveIntoTraffic(trip, 10.0);
    checkPushesOneAway(trip, speedBefore);
};

auto tParked = test("PlayerInTraffic/trafficStopsBehindTheParkedCar") = []
{
    auto trip = Trip {cityWith(streetOfTheLane()), {laneX + 7.f, 600.f}};
    trip.frame();
    trip.frame(seatKey);
    trip.frame(seatKey);
    check(!trip.driver.isDriving() && trip.driver.getCar() != nullptr);

    if (trip.driver.getCar() == nullptr)
        return;

    auto parked = trip.car().pose();
    trip.run(60.0);

    auto* first = trip.nearest(-1.0);
    check(first != nullptr);

    if (first == nullptr)
        return;

    check(trip.gapTo(*first, -1.0) > 2.0 && trip.gapTo(*first, -1.0) < 2.35);
    check(first->velocity.z == 0.0);
    check(trip.deepestOverlap == 0.0);
    check(trip.car().x == parked.x && trip.car().z == parked.z);

    auto id = first->id;
    trip.land({laneX + 7.f, 600.f + (float) View::Driver::parkedCarReach + 30.f},
              0.f);
    trip.run(8.0);
    check(trip.driver.getCar() == nullptr);

    auto left = std::ranges::find(trip.traffic.getBodies(), id, &Body::id);
    check(left == trip.traffic.getBodies().end() || left->velocity.z < -3.0);
};
} // namespace PlayerInTrafficTests
