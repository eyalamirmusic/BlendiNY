#include "Common.h"

#include <blendiny/Traffic/Following.h>

#include <algorithm>

using namespace nano;
using namespace blendiny::Traffic;

namespace FollowingTests
{
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::withNext;

constexpr auto standingGap = 1.84;

Vehicle
    makeCar(RoadPlace place, double speed, VehicleModel model = VehicleModel::Saloon)
{
    auto car = Vehicle {};
    car.kind.model = model;
    car.kind.shell = (VehicleShell) model;
    car.place = place;
    car.speed = speed;
    car.cruisingSpeed = speed;
    return car;
}

Vehicle blockedCar(RoadPlace place)
{
    return makeCar(place, 0.0);
}

RoadGraph straightRoad()
{
    return graphOf({laneAlong(1, {{0, 0}, {1000, 0}})});
}

RoadGraph fiveShortRoads()
{
    return graphOf({withNext(laneAlong(1, {{0, 0}, {250, 0}}), 2),
                    withNext(laneAlong(2, {{250, 0}, {262, 0}}), 3),
                    withNext(laneAlong(3, {{262, 0}, {265, 0}}), 4),
                    withNext(laneAlong(4, {{265, 0}, {280, 0}}), 5),
                    laneAlong(5, {{280, 0}, {400, 0}})});
}

RoadGraph squareLoop(float side)
{
    return graphOf({withNext(laneAlong(1, {{0, 0}, {side, 0}}), 2),
                    withNext(laneAlong(2, {{side, 0}, {side, side}}), 3),
                    withNext(laneAlong(3, {{side, side}, {0, side}}), 4),
                    withNext(laneAlong(4, {{0, side}, {0, 0}}), 1)});
}

void advanceAll(Fleet& fleet, const ActiveRoads& roads, double seconds)
{
    auto plans = eacp::Vector<MotionPlan> {};

    for (auto index = 0; index < fleet.size(); ++index)
        plans.add(planBehind(fleet[index], findLeader(fleet, roads, index)));

    for (auto index = 0; index < fleet.size(); ++index)
        drive(fleet[index], plans[index], roads, seconds);

    fleet.updateRoads();
}

double freeRoadBetween(const Vehicle& rear,
                       double rearDistance,
                       const Vehicle& front,
                       double frontDistance)
{
    return frontDistance - rearDistance
           - (rear.size().length + front.size().length) / 2.0;
}

void checkQueue(double stepsPerSecond, double speed)
{
    auto graph = fiveShortRoads();
    auto roads = ActiveRoads::wholeCity(graph);
    auto fleet = Fleet {graph};
    constexpr auto numCars = 10;

    auto blockedAt = 285.0;
    fleet.add(blockedCar({4, blockedAt - 280.0}));

    auto starts = eacp::Vector<double> {blockedAt};

    for (auto car = 0; car < numCars; ++car)
    {
        starts.add(220.0 - car * 20.0);
        fleet.add(makeCar({0, starts.back()}, speed, (VehicleModel) (car % 10)));
    }

    auto distanceOf = [&](VehicleIndex index)
    { return starts[index] + fleet[index].metresTravelled; };

    auto gapAhead = [&](VehicleIndex index)
    {
        return freeRoadBetween(fleet[index],
                               distanceOf(index),
                               fleet[index - 1],
                               distanceOf(index - 1));
    };

    auto smallestGap = 1000.0;

    for (auto step = 0; step < 90 * stepsPerSecond; ++step)
    {
        advanceAll(fleet, roads, 1.0 / stepsPerSecond);

        for (auto index = 1; index <= numCars; ++index)
            smallestGap = std::min(smallestGap, gapAhead(index));
    }

    check(smallestGap > standingGap - 0.05);

    for (auto index = 1; index <= numCars; ++index)
    {
        check(fleet[index].speed < 0.01);
        check(isNear(gapAhead(index), standingGap, 0.05));
    }
}

auto tQueue15 =
    test("Following/tenCarsQueueAt15StepsASecond") = [] { checkQueue(15.0, 7.8); };

auto tQueue60 =
    test("Following/tenCarsQueueAt60StepsASecond") = [] { checkQueue(60.0, 7.8); };

auto tFastQueue = test("Following/tenFastCarsQueueWithoutOverlap") = []
{
    checkQueue(15.0, 13.0);
    checkQueue(60.0, 13.0);
};

// Mixed vehicles on a loop. The first one stops now and then, and the rest have to
// react to it.
struct StopAndGoLoop
{
    static constexpr auto side = 75.0;
    static constexpr auto numCars = 14;
    static constexpr auto spacing = 4.0 * side / numCars;
    static constexpr auto drivingSeconds = 25.0;
    static constexpr auto stoppedSeconds = 12.0;
    static constexpr auto firstCarBraking = 2.85;

    StopAndGoLoop()
    {
        for (auto index = 0; index < numCars; ++index)
        {
            auto distance = startOf(index);
            auto road = (int) (distance / side);
            auto model = (VehicleModel) (index % 10);
            auto car = makeCar({road, distance - road * side}, 0.0, model);
            car.cruisingSpeed = 9.0 + index % 4;
            fleet.add(car);
        }
    }

    static double startOf(VehicleIndex index)
    {
        return (numCars - 1 - index) * spacing;
    }

    void advance(double seconds)
    {
        now += seconds;
        auto& speed = fleet[0].cruisingSpeed;
        auto isStopping =
            std::fmod(now, drivingSeconds + stoppedSeconds) > drivingSeconds;

        speed = isStopping ? std::max(0.0, speed - firstCarBraking * seconds) : 9.0;
        advanceAll(fleet, roads, seconds);
    }

    double gapAhead(VehicleIndex index) const
    {
        auto front = index == 0 ? numCars - 1 : index - 1;
        auto lap = index == 0 ? 4.0 * side : 0.0;
        return freeRoadBetween(fleet[index],
                               startOf(index) + fleet[index].metresTravelled,
                               fleet[front],
                               startOf(front) + fleet[front].metresTravelled + lap);
    }

    RoadGraph graph = squareLoop((float) side);
    ActiveRoads roads = ActiveRoads::wholeCity(graph);
    Fleet fleet {graph};
    double now = 0.0;
};

void checkStopAndGo(double stepsPerSecond)
{
    constexpr auto walkingSpeed = 1.4;
    auto loop = StopAndGoLoop {};
    auto seconds = 1.0 / stepsPerSecond;
    auto smallestGap = 1000.0;
    auto strongestBraking = 0.0;

    for (auto step = 0; step < 20 * 60 * stepsPerSecond; ++step)
    {
        auto speeds = eacp::Vector<double> {};

        for (auto& car: loop.fleet)
            speeds.add(car.speed);

        loop.advance(seconds);

        for (auto index = 0; index < loop.numCars; ++index)
        {
            auto braking = (speeds[index] - loop.fleet[index].speed) / seconds;

            if (speeds[index] > walkingSpeed)
                strongestBraking = std::max(strongestBraking, braking);

            smallestGap = std::min(smallestGap, loop.gapAhead(index));
        }
    }

    check(smallestGap > standingGap - 0.001);
    check(strongestBraking < 4.5);
    check(loop.fleet[0].metresTravelled > 3000.0);
}

auto tStopAndGo = test("Following/noRearEndHitsInTwentyMinutesOfStopAndGo") = []
{
    for (auto stepsPerSecond: {10.0, 15.0, 60.0})
        checkStopAndGo(stepsPerSecond);
};

auto tStepLength = test("Following/theStepLengthHardlyChangesWhereCarsGetTo") = []
{
    auto distancesAfterAMinute = [](int stepsPerSecond)
    {
        auto loop = StopAndGoLoop {};
        auto distances = eacp::Vector<double> {};

        for (auto step = 1; step <= 60 * stepsPerSecond; ++step)
        {
            loop.advance(1.0 / stepsPerSecond);

            if (step % (5 * stepsPerSecond) == 0)
                for (auto& car: loop.fleet)
                    distances.add(car.metresTravelled);
        }

        return distances;
    };

    auto fine = distancesAfterAMinute(240);

    for (auto stepsPerSecond: {15, 30, 60})
    {
        auto coarse = distancesAfterAMinute(stepsPerSecond);
        auto largestDifference = 0.0;

        for (auto index = 0; index < fine.size(); ++index)
            largestDifference =
                std::max(largestDifference, std::abs(coarse[index] - fine[index]));

        check(largestDifference < 60.0 / stepsPerSecond);
    }
};

auto tStandstill = test("Following/aCarComesToRestOnceAndStaysThere") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);

    for (auto stepsPerSecond: {10, 15, 60, 240})
    {
        auto fleet = Fleet {graph};
        fleet.add(blockedCar({0, 100.0}));
        fleet.add(makeCar({0, 60.0}, 9.0));
        auto neverSpedUp = true;

        auto advance = [&](double seconds)
        {
            auto speedBefore = fleet[1].speed;
            advanceAll(fleet, roads, seconds);
            neverSpedUp = neverSpedUp && fleet[1].speed <= speedBefore;
        };

        for (auto step = 0; step < 20 * stepsPerSecond; ++step)
            advance(1.0 / stepsPerSecond);

        auto restedAt = fleet[1].metresTravelled;
        auto isAtRest = true;

        for (auto step = 0; step < 600; ++step)
        {
            advance(step % 2 == 0 ? 0.1 : 0.004);
            isAtRest = isAtRest && fleet[1].speed == 0.0 && fleet[1].isBraking();
        }

        check(neverSpedUp);
        check(isAtRest);
        check(fleet[1].metresTravelled == restedAt);
    }
};

auto tNewCar = test("Following/onlyANewCarTakesItsPlansSpeedAtOnce") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);
    auto plan = MotionPlan {};
    plan.limitSpeed(4.0);
    constexpr auto step = 0.05;

    auto fast = makeCar({0, 10.0}, 12.0);
    drive(fast, plan, roads, step);
    check(isNear(fast.speed, 4.0));
    check(fast.isBraking());

    auto standing = makeCar({0, 10.0}, 0.0);
    drive(standing, plan, roads, step);
    check(isNear(standing.speed, 2.3 * step));

    auto travelling = makeCar({0, 10.0}, 12.0);
    travelling.metresTravelled = 1.0;
    drive(travelling, plan, roads, step);
    check(isNear(travelling.speed, 12.0 - 7.3 * step));
};

auto tSteadyGap = test("Following/theSteadyGapAt10MetresASecondIs9Point68") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);
    auto fleet = Fleet {graph};
    fleet.add(makeCar({0, 40.0}, 10.0));
    fleet.add(makeCar({0, 20.0}, 10.0));
    fleet[1].cruisingSpeed = 14.0;

    for (auto step = 0; step < 60 * 60; ++step)
        advanceAll(fleet, roads, 1.0 / 60.0);

    check(isNear(fleet[1].speed, 10.0, 0.01));
    check(isNear(
        freeRoadBetween(
            fleet[1], fleet[1].place.distance, fleet[0], fleet[0].place.distance),
        9.68,
        0.05));
};

auto tIntervals = test("Following/heavierVehiclesKeepALongerInterval") = []
{
    auto speedAt = [](VehicleModel model, double gap)
    { return planBehind(makeCar({}, 20.0, model), Leader {gap, 10.0}).speed; };

    check(isNear(speedAt(VehicleModel::Saloon, 7.84), 10.0));
    check(isNear(speedAt(VehicleModel::Van, 9.03), 10.0));
    check(isNear(speedAt(VehicleModel::Truck, 9.82), 10.0));
};

auto tBraking = test("Following/brakingBehindAStandingCarIs2Point5") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);
    auto fleet = Fleet {graph};
    fleet.add(blockedCar({0, 100.0}));
    fleet.add(makeCar({0, 70.0}, 7.8));
    constexpr auto step = 1.0 / 240.0;

    while (fleet[1].speed > 6.0)
        advanceAll(fleet, roads, step);

    auto speedBefore = fleet[1].speed;

    for (auto count = 0; count < 240; ++count)
        advanceAll(fleet, roads, step);

    check(isNear(speedBefore - fleet[1].speed, 2.5, 0.05));
    check(fleet[1].isBraking());
};

auto tAcceleration = test("Following/reachingCruisingSpeedTakes3Point4Seconds") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);

    auto secondsToCruise = [&](VehicleModel model)
    {
        auto car = makeCar({}, 7.8, model);
        car.speed = 0.0;
        auto steps = 0;

        while (car.speed < car.cruisingSpeed && steps < 1000)
        {
            drive(car, planBehind(car, {}), roads, 0.01);
            ++steps;
        }

        return steps * 0.01;
    };

    check(isNear(secondsToCruise(VehicleModel::Saloon), 3.4, 0.05));
    check(isNear(secondsToCruise(VehicleModel::Van), 7.8 / 1.83, 0.05));
    check(isNear(secondsToCruise(VehicleModel::Truck), 7.8 / 1.83, 0.05));
};

auto tLamps = test("Following/brakeLampsGoOutAfterBraking") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);
    auto car = makeCar({}, 7.8);

    drive(car, planBehind(car, {}), roads, 0.05);
    check(!car.isBraking());

    car.cruisingSpeed = 7.5;
    drive(car, planBehind(car, {}), roads, 0.05);
    check(car.isBraking());

    for (auto step = 0; step < 3; ++step)
        drive(car, planBehind(car, {}), roads, 0.05);

    check(car.isBraking());
    drive(car, planBehind(car, {}), roads, 0.05);
    check(!car.isBraking());
};

auto tLampsMovingOff = test("Following/brakeLampsGoOutAtOnceWhenMovingOff") = []
{
    auto graph = straightRoad();
    auto roads = ActiveRoads::wholeCity(graph);
    auto car = makeCar({}, 0.0);

    drive(car, planBehind(car, {}), roads, 0.05);
    check(car.isBraking());

    car.cruisingSpeed = 7.8;
    drive(car, planBehind(car, {}), roads, 0.05);
    check(!car.isBraking());
};

struct WalkerScene
{
    MotionPlan plan() const
    {
        auto limited = planBehind(car, {});
        limitForWalker(limited, car, graph.poseAt(car.place), 5.f, viewer);
        return limited;
    }

    RoadGraph graph = straightRoad();
    ActiveRoads roads = ActiveRoads::wholeCity(graph);
    Vehicle car = makeCar({0, 10.0}, 7.8);
    Viewer viewer {{50.f, 0.f}, 6.7f, true};
};

auto tWalker = test("Following/aCarStops1Point25MetresBeforeAPerson") = []
{
    for (auto stepsPerSecond: {15, 60})
    {
        auto scene = WalkerScene {};

        for (auto step = 0; step < 20 * stepsPerSecond; ++step)
            drive(scene.car, scene.plan(), scene.roads, 1.0 / stepsPerSecond);

        auto front = scene.car.place.distance + scene.car.size().length / 2.0;
        check(scene.car.speed == 0.0);
        check(isNear(50.0 - front, 1.25, 0.05));
    }
};

auto tWalkerRange = test("Following/peopleOutOfTheWayDoNotStopACar") = []
{
    auto stopsFor = [](Viewer viewer)
    {
        auto scene = WalkerScene {};
        scene.viewer = viewer;
        return scene.plan().room < MotionPlan::unlimited;
    };

    check(stopsFor({{30.f, 0.f}, 6.7f, true}));
    check(!stopsFor({{30.f, 0.f}, 6.7f, false}));

    check(stopsFor({{32.9f, 0.f}, 6.7f, true}));
    check(!stopsFor({{33.1f, 0.f}, 6.7f, true}));
    check(!stopsFor({{9.f, 0.f}, 6.7f, true}));

    check(stopsFor({{30.f, 1.9f}, 6.7f, true}));
    check(stopsFor({{30.f, -1.9f}, 6.7f, true}));
    check(!stopsFor({{30.f, 2.1f}, 6.7f, true}));
    check(!stopsFor({{30.f, -2.1f}, 6.7f, true}));

    check(stopsFor({{30.f, 0.f}, 8.4f, true}));
    check(!stopsFor({{30.f, 0.f}, 8.5f, true}));
};

auto tOwnLoop = test("Following/aCarAloneOnALoopNeverFollowsItself") = []
{
    auto graph = squareLoop(4.f);
    auto roads = ActiveRoads::wholeCity(graph);
    auto fleet = Fleet {graph};
    fleet.add(makeCar({0, 1.0}, 7.8));

    for (auto step = 0; step < 600; ++step)
    {
        check(!findLeader(fleet, roads, 0));
        advanceAll(fleet, roads, 1.0 / 60.0);
    }

    check(isNear(fleet[0].speed, 7.8));
    check(isNear(fleet[0].metresTravelled, 78.0));
    check(fleet[0].place.road == 3);
    check(isNear(fleet[0].place.distance, 3.0));
};

auto tSharedLoop = test("Following/aCarOnALoopStopsBehindOneItHasPassed") = []
{
    auto graph = squareLoop(8.f);
    auto roads = ActiveRoads::wholeCity(graph);
    auto fleet = Fleet {graph};
    fleet.add(blockedCar({0, 1.0}));
    fleet.add(makeCar({0, 7.0}, 5.0));

    for (auto step = 0; step < 60 * 20; ++step)
        advanceAll(fleet, roads, 1.0 / 60.0);

    auto roomToRearOfBlocked = 32.0 - 6.0 - fleet[0].size().length;
    check(fleet[1].speed < 0.01);
    check(isNear(fleet[1].metresTravelled, roomToRearOfBlocked - standingGap, 0.05));
};

auto tDeadEnd = test("Following/aCarWithoutASuccessorPassesTheRoadsEnd") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {10, 0}}), 2),
                          laneAlong(2, {{10, 0}, {20, 0}})});
    auto roads = ActiveRoads::wholeCity(graph);
    auto car = makeCar({0, 9.5}, 10.0);

    for (auto step = 0; step < 15; ++step)
        drive(car, planBehind(car, {}), roads, 0.1);

    check(car.place.road == 1);
    check(isNear(car.place.distance, 14.5));
    check(isNear(car.metresTravelled, 15.0));
};
} // namespace FollowingTests
