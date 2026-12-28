#include <blendiny/City/ParkedCars.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/View/Driver.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace SolidParkedCarsTests
{
using namespace nano;
using namespace blendiny;
using namespace blendiny::Movement;

constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto walkerClearance = CollisionWorld::parkedBodyClearance - 0.02;

double millisecondsOf(auto&& work)
{
    auto start = std::chrono::steady_clock::now();
    work();
    auto elapsed = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli> {elapsed}.count();
}

struct City
{
    std::shared_ptr<const CollisionWorld> world;
    std::shared_ptr<const PickupStreets> streets;
    eacp::Vector<Body> bodies;
};

const City& city()
{
    static const auto shared = []
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        auto world = CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
        auto cars =
            blendiny::City::parkedCarsOf(tiles, World::CurbFleet::embedded(), world);
        auto bodies = eacp::Vector<Body> {};

        auto milliseconds = millisecondsOf(
            [&]
            {
                bodies = blendiny::City::bodiesOf(cars);
                world.setParkedBodies(ParkedBodies {bodies});
            });

        eacp::LOG("Making the parked cars solid took ", milliseconds, " ms");

        return City {std::make_shared<const CollisionWorld>(std::move(world)),
                     std::make_shared<const PickupStreets>(tiles),
                     std::move(bodies)};
    }();

    return shared;
}

const ParkedBodies& parked()
{
    return city().world->getParkedBodies();
}

// The cars in line with one, from its rear to its front.
eacp::Vector<Body> rowOf(const Body& car)
{
    constexpr auto halfRow = 60.0;

    auto axes = PlanAxes {car.pose.yaw};
    auto offsetOf = [&](const Body& other)
    { return PlanVector {other.pose.x - car.pose.x, other.pose.z - car.pose.z}; };

    auto row = parked().near({car.pose.x, car.pose.z}, halfRow);
    row.eraseIf([&](const Body& other)
                { return std::abs(axes.acrossOf(offsetOf(other))) > 0.6; });
    std::ranges::sort(
        row, {}, [&](const Body& other) { return axes.alongOf(offsetOf(other)); });

    return row;
}

const eacp::Vector<Body>& fullestRow()
{
    static const auto shared = []
    {
        auto fullest = eacp::Vector<Body> {};

        for (auto index = 0; index < city().bodies.size(); index += 7)
            if (auto row = rowOf(city().bodies[index]); row.size() > fullest.size())
                fullest = row;

        return fullest;
    }();

    return shared;
}

PlanVector beside(const Body& car, double ahead, double right)
{
    auto axes = PlanAxes {car.pose.yaw};
    return {car.pose.x + ahead * axes.forward.x + right * axes.right.x,
            car.pose.z + ahead * axes.forward.z + right * axes.right.z};
}

bool canWalkAt(PlanVector point)
{
    auto rounded = point.rounded();
    return city().world->canStand(rounded, city().world->floorHeight(rounded))
           && !parked().isWithin(point, walkerClearance);
}

struct Walk
{
    double distance = 0.0;
    bool enteredACar = false;
    bool endsAtACar = false;
};

// Leans into the row, whose cars are on the left or, with a negative side, right.
Walk walkAlong(const Body& firstCar, double side, double seconds)
{
    auto start = beside(firstCar, 0.0, side * (firstCar.halfWidth + 0.3));
    auto walker = Walker {*city().world, start};
    auto input = WalkerInput {.forward = 1.0, .yaw = firstCar.pose.yaw - side * 0.1};
    auto walk = Walk {};

    for (auto elapsed = 0.0; elapsed < seconds; elapsed += frameSeconds)
    {
        walker.update(*city().world, input, frameSeconds);
        walk.enteredACar |= parked().isWithin(walker.getPosition(), walkerClearance)
                            || !parked().near(walker.getPosition(), 0.0).empty();
    }

    walk.endsAtACar = parked().isWithin(walker.getPosition(), 0.16);

    auto end = walker.getPosition();
    walk.distance = std::hypot(end.x - start.x, end.z - start.z);
    return walk;
}

auto tAll = test("SolidParkedCars/everyDrawnCarIsSolid") = []
{
    constexpr auto numInSoho = 286 + 131;
    check(parked().size() == 48263 + numInSoho);

    for (auto& car: city().bodies)
        check(parked().isWithin({car.pose.x, car.pose.z}, 0.0));
};

auto tStreet = test("SolidParkedCars/aWalkAlongAFullStreetEntersNoCar") = []
{
    auto& row = fullestRow();
    check(row.size() >= 15);

    auto farthest = 0.0;

    for (auto side: {-1.0, 1.0})
    {
        auto walk = walkAlong(row.front(), side, 40.0);
        eacp::LOG("Walked ", walk.distance, " m along ", row.size(), " cars");
        check(!walk.enteredACar);
        farthest = std::max(farthest, walk.distance);
    }

    check(farthest > 60.0);
};

auto tWalks = test("SolidParkedCars/walksAlongRowsAllOverTheCityEnterNoCar") = []
{
    auto numWalks = 0;
    auto numEntered = 0;
    auto numStuckAtOnce = 0;
    auto numHeldUp = 0;

    for (auto index = 0; index < city().bodies.size(); index += 101)
        for (auto side: {-1.0, 1.0})
        {
            auto& car = city().bodies[index];

            if (!canWalkAt(beside(car, 0.0, side * (car.halfWidth + 0.3))))
                continue;

            auto walk = walkAlong(car, side, 8.0);
            ++numWalks;
            numEntered += walk.enteredACar;
            numStuckAtOnce += walk.distance < 1.0;
            numHeldUp +=
                walk.endsAtACar && walk.distance < 0.75 * 8.0 * Walker::walkSpeed;
        }

    eacp::LOG("Of ",
              numWalks,
              " walks ",
              numStuckAtOnce,
              " ended at once and ",
              numHeldUp,
              " were held up by a car");
    check(numWalks > 700);
    check(numEntered == 0);
    check(numStuckAtOnce < numWalks / 20);
    check(numHeldUp < numWalks / 5);
};

auto tLanding = test("SolidParkedCars/nobodyLandsOrGetsOutInAParkedCar") = []
{
    auto numCars = 0;

    for (auto index = 0; index < city().bodies.size(); index += 211)
    {
        auto& below = city().bodies[index];
        auto wanted = PlanVector {below.pose.x, below.pose.z};
        auto place = findStandingPlace(*city().world, wanted.rounded());

        check(place.has_value());

        if (!place)
            continue;

        auto walker = PlanVector {place->position.x, place->position.z};
        check(!parked().isWithin(walker, 0.3));

        auto pose =
            city().streets->findPlaceForCar(*city().world, walker, below.pose.yaw);

        if (!pose)
            continue;

        ++numCars;
        auto car = Car {.x = pose->x, .z = pose->z, .yaw = pose->yaw};
        check(!parked().overlap(bodyOf(car)));

        auto wayOut = findWayOut(*city().world, car);
        check(wayOut.has_value());
        check(wayOut
              && !parked().isWithin({wayOut->position.x, wayOut->position.z}, 0.3));
    }

    eacp::LOG(numCars, " cars appeared beside parked ones");
    check(numCars > 200);
};

// A clear place on the road from which the car soon hits one of the row.
std::optional<Car>
    carAimedAt(const eacp::Vector<Body>& row, double turn, double speed)
{
    for (auto& target: row)
        for (auto side: {-1.0, 1.0})
        {
            auto away = beside(target, -4.6 * std::cos(turn), side * 4.6);
            auto car = Car {.x = away.x,
                            .z = away.z,
                            .yaw = target.pose.yaw - side * turn,
                            .speed = speed};

            if (canPlaceCar(*city().world, car.pose())
                && !parked().overlap(bodyOf(car)))
                return car;
        }

    return {};
}

auto tDrive = test("SolidParkedCars/drivingIntoARowSlowsTheCarWithoutAJolt") = []
{
    for (auto turn: {0.5, std::numbers::pi / 2.0})
        for (auto speed: {5.0, 15.0})
        {
            auto start = carAimedAt(fullestRow(), turn, speed);
            check(start.has_value());

            if (!start)
                continue;

            auto car = *start;
            auto hasHit = false;
            auto fastestAfterHit = 0.0;
            auto lastSecond = 0.0;

            for (auto frame = 0; frame < 240; ++frame)
            {
                auto before = car;
                auto near = parked().near({car.x, car.z}, 6.0);
                car.advance({.throttle = 0.3},
                            {},
                            *city().world,
                            std::span {near},
                            frameSeconds);

                auto moved = std::hypot(car.x - before.x, car.z - before.z);
                auto speedBefore = std::hypot(before.speed, before.slide);
                check(moved < (speedBefore + 0.5) * frameSeconds + 0.01);
                check(!parked().overlap(bodyOf(car)));

                if (car.lastHit && car.lastHit->bodyId && !hasHit)
                {
                    hasHit = true;
                    fastestAfterHit = std::hypot(car.speed, car.slide);
                }

                if (frame >= 180)
                    lastSecond += moved;
            }

            eacp::LOG("From ",
                      speed,
                      " m/s to ",
                      fastestAfterHit,
                      " m/s; moved ",
                      lastSecond,
                      " m in the last second");
            check(hasHit);
            check(fastestAfterHit < speed * (turn > 1.0 ? 0.4 : 0.97));

            if (turn > 1.0)
                check(lastSecond < 0.05);
        }
};

auto tDriver = test("SolidParkedCars/aDriverIsStoppedByParkedCars") = []
{
    auto numHits = 0;

    for (auto index = 0; index < city().bodies.size(); index += 4001)
    {
        auto& below = city().bodies[index];
        auto camera = View::FlyingCamera {};
        camera.setPosition({(float) below.pose.x, 60.f, (float) below.pose.z});

        auto player = View::Player {camera};
        player.setWorld(city().world);
        player.walk();

        auto driver = View::Driver {};
        driver.setWorld(city().world, city().streets);
        driver.update(player, {.getInOrOut = true});

        if (!driver.isDriving())
            continue;

        for (auto frame = 0; frame < 480; ++frame)
        {
            driver.update(player,
                          {.pedals = 0.6,
                           .steering = frame % 240 < 120 ? 0.4 : -0.4,
                           .seconds = frame % 7 == 0 ? 0.1 : frameSeconds});
            check(!parked().overlap(bodyOf(*driver.getCar())));
        }

        auto& hit = driver.getCar()->lastHit;
        numHits += hit && hit->bodyId;
    }

    eacp::LOG(numHits, " drives last hit a parked car");
    check(numHits > 0);
};

auto tCost = test("SolidParkedCars/lookingThemUpIsQuick") = []
{
    constexpr auto numLookups = 100000;
    auto numFound = 0;

    auto perLookup = [&](auto&& lookup)
    {
        return 1e6 / numLookups
               * millisecondsOf(
                   [&]
                   {
                       for (auto index = 0; index < numLookups; ++index)
                       {
                           auto& pose =
                               city().bodies[index * 7 % city().bodies.size()].pose;
                           lookup(PlanVector {pose.x + 1.2, pose.z + 0.4});
                       }
                   });
    };

    auto point = perLookup(
        [&](PlanVector at)
        { numFound += parked().isWithin(at, CollisionWorld::parkedBodyClearance); });
    auto near =
        perLookup([&](PlanVector at) { numFound += parked().near(at, 5.3).size(); });

    eacp::LOG("A point takes ", point, " ns and a car's surroundings ", near, " ns");
    check(numFound > numLookups);
    check(point < 20000.0);
    check(near < 20000.0);
};
} // namespace SolidParkedCarsTests
