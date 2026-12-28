#include "Common.h"

#include <CityTraffic.h>

#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/PlanAxes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;

namespace PushedParkedCarsTests
{
using namespace blendiny;
using Movement::Body;
using Movement::PlanVector;
using World::PointXZ;

constexpr auto frameSeconds = 1.0 / 60.0;

// A lane leads uptown on a road 160 m wide, with cars parked beside it. East of the
// terrain's grid, where its height is 0.
constexpr auto laneX = 4080.f;
constexpr auto laneStart = 800.f;
constexpr auto laneMiddle = 450.f;
constexpr auto laneEnd = 50.f;
constexpr auto kerbX = laneX + 2.9f;
constexpr auto firstCarZ = 600.f;
constexpr auto metresPerCar = 7.6f;

std::shared_ptr<const LoadedCity> cityWithParkedCars(int numCars)
{
    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = {{0.f, 0.f}, {160.f, 0.f}, {160.f, 160.f}, {0.f, 160.f}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto tiles = eacp::Vector<World::Tile> {};

    for (auto row = 0; row < 5; ++row)
    {
        auto& tile = tiles.create();
        tile.key = {25, row};
        tile.ground = {road};
    }

    auto lane = World::TrafficLane {};
    lane.id = 1;
    lane.speed = 7.8f;
    lane.next = 2;
    lane.path = {{laneX, laneStart}, {laneX, laneMiddle}};

    auto rest = World::TrafficLane {};
    rest.id = 2;
    rest.speed = lane.speed;
    rest.path = {{laneX, laneMiddle}, {laneX, laneEnd}};

    for (auto index = 0; index < numCars; ++index)
        lane.stalls.add(
            {.position = {kerbX, firstCarZ - metresPerCar * (float) index},
             .yaw = std::numbers::pi_v<float>});

    tiles[4].trafficLanes = {lane};
    tiles[2].trafficLanes = {rest};

    return std::make_shared<const LoadedCity>(tiles,
                                              World::Soho::embedded(),
                                              eacp::Vector<World::Building> {},
                                              World::CurbFleet {});
}

double speedOf(const Body& body)
{
    return std::hypot(body.velocity.x, body.velocity.z);
}

double distanceBetween(const Body& a, const Body& b)
{
    return std::hypot(a.pose.x - b.pose.x, a.pose.z - b.pose.z);
}

PlanVector positionOf(const Body& body)
{
    return {body.pose.x, body.pose.z};
}

Movement::ParkedBodies::MovedBody findMoved(const Movement::ParkedBodies& parked,
                                            int id)
{
    for (auto& moved: parked.getMoved())
        if (moved.body.id == id)
            return moved;

    return {};
}

// A car without a driver's camera or a person, played the way the app does.
struct Crash
{
    explicit Crash(int numCars)
        : place(cityWithParkedCars(numCars))
    {
        traffic.start(place);
        car.x = kerbX;
        car.z = firstCarZ + 15.f;
        world = traffic.getWorld();
    }

    const Movement::ParkedBodies& parked() const { return world->getParkedBodies(); }

    Body parkedCar(int id) const
    {
        return *parked().find(id,
                              {kerbX, firstCarZ - metresPerCar * (float) (id - 1)});
    }

    void frame(const Movement::DriverInput& input)
    {
        traffic.update({.position = {kerbX + 50.f, firstCarZ}}, frameSeconds, &car);

        auto near = parked().near({car.x, car.z}, 6.0);
        near.addFrom(traffic.getBodies());
        auto before = near;
        car.advance(input, {}, *world, std::span {near}, frameSeconds);

        auto pushed = eacp::Vector<Body> {};

        for (auto index = 0; index < near.size(); ++index)
            if (distanceBetween(near[index], before[index]) > 0.0
                || speedOf(near[index]) != speedOf(before[index])
                || near[index].spin != before[index].spin)
                pushed.add(near[index]);

        traffic.strike(pushed);
        check(isEveryCarDrawnOnce());
        check(!parked().overlap(Movement::bodyOf(car)));
    }

    void run(double seconds, const Movement::DriverInput& input = {})
    {
        for (auto count = std::lround(seconds / frameSeconds); count > 0; --count)
            frame(input);
    }

    // Returns the frame's momentum change, as a share of what the car had before.
    double driveUntilTheHit(double speed)
    {
        car.speed = speed;

        for (auto count = 0; count < 600; ++count)
        {
            auto before = car.speed;
            frame({.throttle = car.speed < speed ? 0.5 : 0.0});

            if (parked().getMoved().empty())
                continue;

            auto momentumBefore = Movement::bodyOf(car).mass * before;
            auto momentum =
                -Movement::bodyOf(car).mass * Movement::bodyOf(car).velocity.z;

            for (auto& [body, parkingPlace]: parked().getMoved())
                momentum -= body.mass * body.velocity.z;

            return momentum / momentumBefore - 1.0;
        }

        return 1.0;
    }

    bool isEveryCarDrawnOnce() const
    {
        auto missing = traffic.getMovedParkedCars();
        auto& cars = traffic.getCars();
        auto numTraffic = traffic.getBodies().size();

        if (cars.size() != numTraffic + (int) missing.size()
            || (int) missing.size() != parked().getMoved().size())
            return false;

        for (auto& [body, parkingPlace]: parked().getMoved())
        {
            auto middle = positionOf(body).rounded();
            auto number = parkedCarNumberOf(body);
            auto isDrawnThere = [&](const Render::CarInstance& car)
            {
                return car.position.x == middle.x && car.position.z == middle.z
                       && std::ranges::equal(
                           car.paint.values,
                           place->getParkedCar(number).paint.values);
            };

            if (std::ranges::count_if(cars, isDrawnThere) != 1
                || std::ranges::count(missing, number) != 1)
                return false;
        }

        return true;
    }

    std::shared_ptr<const LoadedCity> place;
    std::shared_ptr<const Movement::CollisionWorld> world;
    CityTraffic traffic;
    Movement::Car car;
};

auto tHit = test("PushedParkedCars/aHitCarSlidesAwayAndStaysThere") = []
{
    for (auto speed: {5.0, 15.0})
    {
        auto crash = Crash {1};
        auto start = crash.parkedCar(1);
        auto lost = crash.driveUntilTheHit(speed);
        auto speedAfter = crash.car.speed;
        auto pushedSpeed = speedOf(findMoved(crash.parked(), 1).body);
        crash.run(5.0, {.handbrake = true});

        auto end = findMoved(crash.parked(), 1).body;
        auto metres = distanceBetween(start, end);
        eacp::LOG("Hit at ",
                  speed,
                  " m/s, the car went on with ",
                  speedAfter,
                  " m/s and pushed one of ",
                  start.mass,
                  " kg away with ",
                  pushedSpeed,
                  " m/s for ",
                  metres,
                  " m; momentum changed by ",
                  100.0 * lost,
                  "%");

        check(std::abs(lost) < 0.03);
        check(speedAfter < 0.75 * speed);
        check(pushedSpeed > 0.4 * speed);
        check(metres > pushedSpeed * pushedSpeed / (2.0 * 6.92) - 0.2);
        check(metres < pushedSpeed * pushedSpeed / (2.0 * 6.92) + 0.8);
        check(speedOf(end) == 0.0 && end.spin == 0.0);
        check(crash.traffic.struckCarCount() == 0);

        crash.run(5.0, {.handbrake = true});
        check(distanceBetween(end, findMoved(crash.parked(), 1).body) == 0.0);
    }
};

auto tTouch = test("PushedParkedCars/aLightTouchMovesNothing") = []
{
    auto crash = Crash {1};
    crash.car.z = firstCarZ + 5.5;
    crash.car.speed = 0.4;
    crash.run(3.0);
    check(crash.parked().getMoved().empty());
};

auto tRow = test("PushedParkedCars/aRowPushesItsNextCars") = []
{
    auto crash = Crash {6};
    crash.driveUntilTheHit(20.0);
    crash.run(6.0, {.handbrake = true});

    auto& moved = crash.parked().getMoved();
    eacp::LOG("At 20 m/s, ", moved.size(), " cars of a row moved");
    check(moved.size() >= 2);
    check(crash.traffic.struckCarCount() == 0);

    for (auto& [body, parkingPlace]: moved)
    {
        eacp::LOG("  one by ", distanceBetween(body, parkingPlace), " m");

        for (auto& other: crash.parked().near(positionOf(body), 8.0))
            check(other.id == body.id || !Movement::contactBetween(body, other));
    }
};

auto tRepeats = test("PushedParkedCars/theSameCrashEndsTheSameWay") = []
{
    auto play = []
    {
        auto crash = Crash {6};
        crash.driveUntilTheHit(17.0);
        crash.run(4.0, {.throttle = 1.0, .steering = 0.2});
        return crash.parked().getMoved();
    };

    using MovedBody = Movement::ParkedBodies::MovedBody;
    auto isSame = [](const MovedBody& a, const MovedBody& b)
    {
        return a.body.id == b.body.id && a.body.pose.x == b.body.pose.x
               && a.body.pose.z == b.body.pose.z
               && a.body.pose.yaw == b.body.pose.yaw;
    };

    check(std::ranges::equal(play(), play(), isSame));
};

auto tWalk = test("PushedParkedCars/aWalkerMeetsTheCarWhereItLies") = []
{
    auto crash = Crash {1};
    crash.driveUntilTheHit(15.0);
    crash.run(5.0, {.handbrake = true});
    auto [car, parkingPlace] = findMoved(crash.parked(), 1);
    auto& world = *crash.world;

    // Straight at the car from all around it, then past it.
    for (auto index = 0; index < 24; ++index)
    {
        auto yaw = 2.0 * std::numbers::pi * index / 24.0;
        auto axes = Movement::PlanAxes {yaw};
        auto walker = Movement::Walker {world,
                                        {car.pose.x - 7.0 * axes.forward.x + 0.7,
                                         car.pose.z - 7.0 * axes.forward.z}};

        for (auto frame = 0; frame < 480; ++frame)
        {
            walker.update(world, {.forward = 1.0, .yaw = yaw}, frameSeconds);
            check(!crash.parked().isWithin(walker.getPosition(), 0.1));
            check(crash.parked().near(walker.getPosition(), 0.0).empty());
        }
    }

    check(!crash.parked().isWithin(positionOf(parkingPlace), 0.2)
          || distanceBetween(car, parkingPlace) < 3.0);
    check(crash.place->getWorld().getParkedBodies().isWithin(
        positionOf(parkingPlace), 0.0));
};

auto tChain = test("PushedParkedCars/onePushesAMovingCarAndTheOtherWayRound") = []
{
    auto crash = Crash {1};
    auto isBeside = [&](const Body& body)
    { return std::abs(body.pose.z - (firstCarZ + 4.0)) < 1.0; };

    crash.car.x = kerbX + 40.0;

    for (auto frame = 0; frame < 6000; ++frame)
    {
        crash.frame({.handbrake = true});

        if (std::ranges::any_of(crash.traffic.getBodies(), isBeside))
            break;
    }

    auto hit = std::ranges::find_if(crash.traffic.getBodies(), isBeside);
    check(hit != crash.traffic.getBodies().end());

    if (hit == crash.traffic.getBodies().end())
        return;

    auto shoved = *hit;
    shoved.velocity = {7.0, -7.0};
    crash.traffic.strike(std::span {&shoved, 1});
    crash.run(0.7, {.handbrake = true});
    check(crash.parked().getMoved().size() == 1);

    crash.run(40.0, {.handbrake = true});
    check(crash.traffic.struckCarCount() == 0);
};

Sight sightFrom(PointXZ eye, float yaw)
{
    auto camera = View::CameraPose {};
    camera.position = {eye.x, 2.f, eye.z};
    camera.yaw = yaw;
    return {camera, 16.f / 9.f};
}

auto tLane = test("PushedParkedCars/trafficWaitsUntilTheCarIsPutBack") = []
{
    auto crash = Crash {2};
    auto& traffic = crash.traffic;
    crash.car.x = kerbX + 40.0;
    crash.frame({});

    auto parkingPlace = crash.parkedCar(1);
    auto shoved = parkingPlace;
    shoved.velocity = {-6.0, 0.0};
    traffic.strike(std::span {&shoved, 1});
    auto deepest = 0.0;

    auto isBehind = [&](const Body& body)
    { return body.pose.z > parkingPlace.pose.z; };

    // Lets those go that had passed the place before the hit.
    crash.run(8.0, {.handbrake = true});

    for (auto frame = 0; frame < 60 * 60; ++frame)
    {
        crash.frame({.handbrake = true});
        auto lying = findMoved(crash.parked(), 1).body;

        for (auto& body: traffic.getBodies())
            if (auto contact = Movement::contactBetween(body, lying))
                deepest = std::max(deepest, contact->depth);
    }

    auto lying = findMoved(crash.parked(), 1).body;
    auto numWaiting = std::ranges::count_if(traffic.getBodies(), isBehind);
    auto closest = 1000.0;

    for (auto& body: traffic.getBodies())
        if (isBehind(body))
            closest = std::min(closest,
                               body.pose.z - body.halfLength - lying.pose.z
                                   - lying.halfLength);

    eacp::LOG("A car ",
              std::abs(lying.pose.x - laneX),
              " m from the middle of the lane holds up ",
              numWaiting,
              " cars, the first of them ",
              closest,
              " m behind it");
    check(std::abs(lying.pose.x - laneX) < 1.8);
    check(deepest == 0.0);
    check(numWaiting >= 5);
    check(closest > 0.8 && closest < 2.6);

    auto isStanding = [](const Body& body) { return speedOf(body) < 0.01; };
    auto isPutBack = [&] { return crash.parked().getMoved().empty(); };
    check(std::ranges::count_if(traffic.getBodies(), isStanding) >= 5);

    constexpr auto uptown = 0.f;
    constexpr auto downtown = std::numbers::pi_v<float>;
    auto farDowntown = PointXZ {kerbX, firstCarZ + 200.f};
    auto nearby = PointXZ {kerbX, firstCarZ + 140.f};

    traffic.putBackParkedCars(sightFrom(nearby, downtown));
    check(!isPutBack());
    traffic.putBackParkedCars(sightFrom(farDowntown, uptown));
    check(!isPutBack());
    traffic.putBackParkedCars(sightFrom(farDowntown, downtown));
    check(isPutBack());
    check(crash.isEveryCarDrawnOnce());
    check(distanceBetween(crash.parkedCar(1), parkingPlace) == 0.0);

    crash.run(20.0, {.handbrake = true});
    check(std::ranges::count_if(traffic.getBodies(), isStanding) == 0);
};

auto tPlaceTaken = test("PushedParkedCars/noneIsPutBackIntoAnotherCar") = []
{
    auto crash = Crash {2};
    crash.car.x = kerbX + 40.0;
    crash.frame({});

    auto away = PlanVector {kerbX, firstCarZ + 200.f};
    auto unseen = sightFrom(away.rounded(), std::numbers::pi_v<float>);
    auto world = Movement::CollisionWorld {*crash.world};
    auto& parked = world.getParkedBodies();
    auto first = crash.parkedCar(1);
    auto second = crash.parkedCar(2);

    // The second one slides into the place of the first.
    auto pushed = first;
    pushed.pose.x += 8.0;
    parked.move(pushed);
    pushed = second;
    pushed.pose.z = first.pose.z + 1.0;
    pushed.velocity.x = 1.0;
    parked.move(pushed);

    putBackUnseen(world, {}, unseen);
    check(parked.getMoved().size() == 2);

    pushed.velocity.x = 0.0;
    parked.move(pushed);
    putBackUnseen(world, {}, unseen);
    check(parked.getMoved().empty());

    parked.move(pushed);
    auto inThePlace = second;
    inThePlace.id = -1;
    putBackUnseen(world, std::span {&inThePlace, 1}, unseen);
    check(parked.getMoved().size() == 1);
};
} // namespace PushedParkedCarsTests
