#include "PlayerTrip.h"
#include "TestStreets.h"

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <numbers>
#include <string_view>

using namespace nano;

namespace TightSpotsTests
{
using namespace PlayerInTrafficTests;

constexpr auto laneX = 4080.f;
constexpr auto laneSpacing = 3.4f;
constexpr auto numLanes = 4;
constexpr auto laneStart = 800.f;
constexpr auto laneMiddle = 400.f;
constexpr auto laneEnd = 10.f;

// East of the lanes, and led uptown like them.
constexpr auto sideStreetX = 4100.f;
constexpr auto sideStreetEnd = 500.0;
constexpr auto crossStreetZ = 560.f;

constexpr auto uptown = 0.0;
constexpr auto eastwards = std::numbers::pi / 2.0;

constexpr auto halfLength = 2.45;
constexpr auto halfWidth = 0.9625;

using Ground = eacp::Vector<World::GroundLayer>;
using Stalls = eacp::Vector<World::ParkingStall>;

const auto openRoad = Ground {asphalt({0.f, 0.f}, {160.f, 160.f})};

// The side street is 10.4 m wide, and kerbs close its uptown end.
const auto deadEnd = Ground {asphalt({0.f, 0.f}, {90.f, 160.f}),
                             asphalt({94.8f, 20.f}, {105.2f, 160.f})};

const auto sideStreet = oneWayStreet({sideStreetX, 790.f}, {sideStreetX, 300.f});
const auto crossStreet =
    oneWayStreet({4150.f, crossStreetZ}, {4010.f, crossStreetZ});

World::ParkingStall stallAt(double x, double z, double yaw)
{
    return {.position = {(float) x, (float) z},
            .yaw = (float) (std::numbers::pi + yaw)};
}

// The player's car appears on the street.
std::shared_ptr<const LoadedCity> cityWith(const World::StreetSegment& street,
                                           const Ground& ground,
                                           const Stalls& stalls = {})
{
    auto tiles = eacp::Vector<World::Tile> {};

    for (auto row = 0; row < 5; ++row)
    {
        auto& tile = tiles.create();
        tile.key = {25, row};
        tile.ground = ground;
    }

    for (auto index = 0; index < numLanes; ++index)
    {
        auto x = laneX - laneSpacing * (float) index;

        auto lane = World::TrafficLane {};
        lane.id = 1 + 2 * index;
        lane.next = lane.id + 1;
        lane.speed = 7.8f;
        lane.path = {{x, laneStart}, {x, laneMiddle}};

        auto rest = World::TrafficLane {};
        rest.id = lane.id + 1;
        rest.speed = lane.speed;
        rest.path = {{x, laneMiddle}, {x, laneEnd}};

        if (index == 0)
            lane.stalls = stalls;

        tiles[4].trafficLanes.add(lane);
        tiles[2].trafficLanes.add(rest);
    }

    tiles.front().streets = {street};

    return std::make_shared<const LoadedCity>(tiles,
                                              World::Soho::embedded(),
                                              eacp::Vector<World::Building> {},
                                              World::CurbFleet {});
}

struct CarAt
{
    Movement::CarPose pose;
    Movement::PlanVector velocity {};
};

using Cars = eacp::Vector<CarAt>;

// The player sits in a car on the street, among cars that are put in their places.
struct Situation
{
    Situation(std::shared_ptr<const LoadedCity> city,
              PointXZ start,
              double framesPerSecondToUse)
        : trip(std::move(city), start)
        , framesPerSecond(framesPerSecondToUse)
    {
        trip.run(3.0);
        trip.frame(seatKey);
        check(trip.driver.isDriving());
    }

    // The traffic lends the cars, but all get the same size and weight.
    void place(const Cars& cars)
    {
        constexpr auto mass = 1490.0;
        auto placed = eacp::Vector<Body> {};

        for (auto& body: trip.traffic.getBodies())
        {
            if (placed.size() == cars.size())
                break;

            if (body.keepsLane || body.halfLength > halfLength + 0.001)
                continue;

            auto& car = cars[placed.size()];
            auto& added =
                placed.add(Body::box(car.pose, halfLength, halfWidth, mass));
            added.id = body.id;
            added.velocity = car.velocity;
        }

        check(placed.size() == cars.size());
        trip.traffic.strike(placed);
        check(overlapOfOthers() == 0.0 && trip.overlap() == 0.0);
    }

    void frame(const DriverControls& controls)
    {
        trip.frame(controls, 1.0 / framesPerSecond);
        deepest = std::max(deepest, overlapOfOthers());
        mostStruck = std::max(mostStruck, trip.traffic.struckCarCount());
    }

    void run(double seconds, const DriverControls& controls)
    {
        for (auto count = std::lround(seconds * framesPerSecond); count > 0; --count)
            frame(controls);
    }

    void accelerateTo(double speed)
    {
        for (auto count = 0; count < 600 && trip.car().speed < speed; ++count)
            frame({.pedals = 1.0});

        check(trip.car().speed >= speed);
    }

    double overlapOfOthers() const
    {
        return std::max(deepestOverlapInTraffic(trip.traffic),
                        deepestOverlapWithPushed(trip));
    }

    // Gives the cars time to settle first.
    void checkNoneIsInsideAnother(std::string_view name)
    {
        run(12.0, {.handbrake = true});

        eacp::LOG(name,
                  " at ",
                  framesPerSecond,
                  " frames/s: ",
                  mostStruck,
                  " cars struck, overlap up to ",
                  deepest,
                  " m and ",
                  overlapOfOthers(),
                  " m at the end; the player's car up to ",
                  trip.deepestOverlap,
                  " m");
        check(trip.deepestOverlap == 0.0);
        check(deepest < 0.05);
        check(overlapOfOthers() < 0.0025);
    }

    Trip trip;
    double framesPerSecond;
    double deepest = 0.0;
    int mostStruck = 0;
};

constexpr auto besideTheSideStreet = PointXZ {sideStreetX + 3.f, 634.f};

// Its first car stands at the kerb that closes the side street.
Cars queueToTheKerb(int numCars, double yaw)
{
    constexpr auto gap = 0.02;
    auto half = yaw == uptown ? halfLength : halfWidth;
    auto cars = Cars {};

    for (auto index = 0; index < numCars; ++index)
        cars.add(
            {{.x = sideStreetX,
              .z = sideStreetEnd + gap + half + (2.0 * half + gap) * (double) index,
              .yaw = yaw}});

    return cars;
}

auto tQueue = test("TightSpots/aQueueIsPushedAgainstAKerbFromBehind") = []
{
    auto city = cityWith(sideStreet, deadEnd);

    for (auto framesPerSecond: {60.0, 25.0})
        for (auto speed: {5.0, 13.0, 16.0})
        {
            auto situation = Situation {city, besideTheSideStreet, framesPerSecond};
            situation.accelerateTo(speed);
            situation.place(queueToTheKerb(8, uptown));
            situation.run(8.0, {.pedals = 1.0});
            check(situation.trip.hasHitTraffic());
            situation.checkNoneIsInsideAnother("A queue");
        }
};

auto tSideways = test("TightSpots/aRowIsPushedSidewaysAgainstAKerb") = []
{
    auto city = cityWith(sideStreet, deadEnd);

    for (auto framesPerSecond: {60.0, 25.0})
        for (auto speed: {8.0, 12.5, 18.0})
        {
            auto situation = Situation {city, besideTheSideStreet, framesPerSecond};
            situation.accelerateTo(speed);
            situation.place(queueToTheKerb(8, eastwards));
            situation.run(8.0, {.pedals = 1.0});
            check(situation.trip.hasHitTraffic());
            situation.checkNoneIsInsideAnother("A row, sideways");
        }
};

auto tSqueezed = test("TightSpots/thePlayerIsSqueezedAgainstAParkedCar") = []
{
    constexpr auto start = PointXZ {sideStreetX + 3.f, 620.f};
    constexpr auto spaceBeside = 0.1;

    auto besideThePlayer = 2.0 * halfWidth + spaceBeside;
    auto stalls = Stalls {};

    for (auto index = 0; index < 4; ++index)
        stalls.add(stallAt(
            sideStreetX + besideThePlayer, 621.0 - 5.2 * (double) index, uptown));

    auto city = cityWith(sideStreet, openRoad, stalls);

    for (auto framesPerSecond: {60.0, 25.0})
        for (auto speed: {2.0, 5.0, 8.0})
        {
            auto situation = Situation {city, start, framesPerSecond};
            auto& car = situation.trip.car();
            auto cars = Cars {};

            for (auto index = 0; index < 3; ++index)
                cars.add({{.x = car.x - (besideThePlayer + 0.3) * (index + 1),
                           .z = car.z + 0.6 * index,
                           .yaw = 0.05},
                          {speed, -1.0}});

            situation.place(cars);
            situation.run(1.0, {.handbrake = true});
            situation.run(1.5, {.pedals = 1.0, .steering = 0.4});
            situation.run(1.5, {.pedals = -1.0, .steering = -0.4});
            check(situation.trip.hasHitTraffic()
                  || !situation.trip.parkedBodies().getMoved().empty());
            situation.checkNoneIsInsideAnother("The player squeezed");
        }
};

// Two cars were knocked over the parking lane and return through a gap that is too
// narrow for them.
struct NarrowGap
{
    double framesPerSecond;
    CarAt nearCar;
    CarAt behind;
    CarAt ahead;
};

auto tGap = test("TightSpots/knockedCarsReturnThroughTooNarrowAGap") = []
{
    constexpr auto farAway = PointXZ {sideStreetX + 3.f, 700.f};

    auto gaps = eacp::Vector<NarrowGap> {{60.0,
                                          {{4089.76, 602.92, -0.06}, {-3.86, -1.51}},
                                          {{4086.07, 604.4, 0.34}},
                                          {{4085.27, 595.6, -0.05}}},
                                         {60.0,
                                          {{4088.5, 603.27, -0.21}, {-2.66, -1.48}},
                                          {{4085.87, 604.53, 0.34}},
                                          {{4085.93, 595.47, -0.33}}},
                                         {25.0,
                                          {{4087.34, 602.67, -0.28}, {-1.36, -1.22}},
                                          {{4084.77, 604.38, -0.05}},
                                          {{4084.93, 595.62, -0.28}}}};

    for (auto& gap: gaps)
    {
        auto stalls = Stalls {};

        for (auto& parked: {gap.behind.pose, gap.ahead.pose})
            stalls.add(stallAt(parked.x, parked.z, parked.yaw));

        auto situation = Situation {
            cityWith(sideStreet, openRoad, stalls), farAway, gap.framesPerSecond};
        auto farCar = gap.nearCar;
        farCar.pose.x += 2.4;
        situation.place({gap.nearCar, farCar});
        situation.run(12.0, {.handbrake = true});
        check(!situation.trip.parkedBodies().getMoved().empty());
        situation.checkNoneIsInsideAnother("Two in a narrow gap");
    }
};

constexpr auto besideTheCrossStreet = PointXZ {4125.f, crossStreetZ + 3.f};

auto tNextLane = test("TightSpots/aCarIsPushedIntoTheNextLanesTraffic") = []
{
    auto city = cityWith(crossStreet, openRoad);

    for (auto framesPerSecond: {60.0, 25.0})
        for (auto speed: {6.0, 10.0, 14.0})
        {
            auto situation = Situation {city, besideTheCrossStreet, framesPerSecond};
            situation.accelerateTo(speed);
            auto& car = situation.trip.car();
            auto x = car.x - 7.0;
            auto cars = Cars {{{.x = x, .z = car.z}}};

            for (auto index = 0; index < 3; ++index)
                cars.add(
                    {{.x = x - laneSpacing, .z = car.z + 5.4 * index}, {0.0, -7.0}});

            situation.place(cars);
            situation.run(3.0, {.pedals = 1.0});
            check(situation.trip.hasHitTraffic());
            situation.checkNoneIsInsideAnother("One pushed into the next lane");
        }
};

auto tAcross = test("TightSpots/thePlayerStopsAcrossALane") = []
{
    auto city = cityWith(crossStreet, openRoad);

    for (auto framesPerSecond: {60.0, 25.0})
        for (auto metresAway: {5.5, 9.0, 14.0})
        {
            auto situation = Situation {city, besideTheCrossStreet, framesPerSecond};
            auto& car = situation.trip.car();

            for (auto count = 0; count < 1200 && car.x > laneX + 4.0; ++count)
                situation.frame({.pedals = car.speed < 6.0 ? 1.0 : 0.0});

            for (auto count = 0; count < 600 && car.speed > 0.0; ++count)
                situation.frame({.handbrake = true});

            auto cars = Cars {};

            for (auto index = 0; index < 3; ++index)
                cars.add({{.x = car.x, .z = car.z + metresAway + 5.2 * index},
                          {0.0, -8.0}});

            situation.place(cars);
            situation.run(20.0, {.handbrake = true});
            check(std::abs(car.x - laneX) < 4.0);
            situation.checkNoneIsInsideAnother("The player across a lane");
        }
};
} // namespace TightSpotsTests
