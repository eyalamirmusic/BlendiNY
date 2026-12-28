#include "DrivingScene.h"

using namespace nano;
using namespace blendiny::Traffic;

namespace JunctionsTests
{
using blendiny::World::TrafficLane;
using TrafficTests::cruisingSpeed;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::withNext;
using Scene = TrafficTests::DrivingScene;

constexpr auto stopDistance = 9.0;

TrafficLane endingAt(TrafficLane lane, int node, double stop = stopDistance)
{
    lane.node = node;
    lane.stopDistance = (float) stop;
    return lane;
}

TrafficLane withSignal(TrafficLane lane, bool isCrosstown)
{
    lane.hasSignal = true;
    lane.isCrosstown = isCrosstown;
    return lane;
}

// The roads of a crossing at (100, 0).
constexpr auto eastIn = 0;
constexpr auto eastOut = 1;
constexpr auto northIn = 2;
constexpr auto westIn = 4;

eacp::Vector<TrafficLane> crossing(float westboundZ = -3.5f)
{
    return {
        endingAt(withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2), 1),
        laneAlong(2, {{100, 0}, {200, 0}}),
        endingAt(withNext(laneAlong(3, {{100, 100}, {100, 0}}), 4), 1),
        laneAlong(4, {{100, 0}, {100, -100}}),
        endingAt(withNext(laneAlong(5, {{200, westboundZ}, {100, westboundZ}}), 6),
                 1),
        laneAlong(6, {{100, westboundZ}, {0, westboundZ}})};
}

eacp::Vector<TrafficLane> signalledCrossing()
{
    auto lanes = crossing();
    lanes[eastIn] = withSignal(lanes[eastIn], true);
    lanes[northIn] = withSignal(lanes[northIn], false);
    lanes[westIn] = withSignal(lanes[westIn], true);
    return lanes;
}

struct BusyRun
{
    void feed(RoadIndex road)
    {
        auto& waiting = scene.fleet.onRoad(road);

        if (!waiting.empty() && scene.fleet[waiting[0]].place.distance < 20.0)
            return;

        auto index = scene.add(road, 3.0);
        auto isTruck = ++added % 4 == 0;

        if (isTruck)
            scene.fleet[index].kind.shell = VehicleShell::BoxTruck;
    }

    void checkEntries()
    {
        for (auto index = 0; index < scene.fleet.size(); ++index)
        {
            auto& vehicle = scene.fleet[index];
            auto& road = scene.graph[vehicle.place.road];

            if (!road.node)
                continue;

            if (vehicle.holds.empty() && scene.clearanceOf(index) < -0.001)
                ++linesPassedWithoutHold;
        }
    }

    void countNewHolds(const eacp::Vector<char>& hadHold, double stepTime)
    {
        for (auto index = 0; index < hadHold.size(); ++index)
        {
            auto& vehicle = scene.fleet[index];

            if (hadHold[index] || vehicle.holds.empty())
                continue;

            ++entries;
            auto isNorthbound = vehicle.holds[0].road == northIn;
            auto axis = isNorthbound ? StreetAxis::Uptown : StreetAxis::Crosstown;
            northboundEntries += isNorthbound;

            if (lightFor(axis, signalPhaseAt(stepTime)) == SignalLight::Red)
                ++entriesOnRed;
        }
    }

    void run(double seconds, double stepSeconds)
    {
        while (scene.time < seconds)
        {
            feed(eastIn);
            feed(northIn);
            feed(westIn);

            auto hadHold = eacp::Vector<char> {};

            for (auto& vehicle: scene.fleet)
                hadHold.add(!vehicle.holds.empty());

            auto plans = scene.planAll(stepSeconds);
            countNewHolds(hadHold, scene.time);
            scene.moveAll(plans, stepSeconds);
            checkEntries();
            overlaps += scene.anyOverlap();
        }
    }

    Scene scene;
    int added = 0;
    int entries = 0;
    int northboundEntries = 0;
    int entriesOnRed = 0;
    int linesPassedWithoutHold = 0;
    int overlaps = 0;
};

auto tRed = test("Junctions/nobodyPassesARedLine") = []
{
    for (auto stepSeconds: {1.0 / 60.0, 1.0 / 15.0, 0.1})
    {
        auto busy = BusyRun {Scene {signalledCrossing()}};
        busy.run(4.0 * signalCycleSeconds, stepSeconds);

        check(busy.entriesOnRed == 0);
        check(busy.linesPassedWithoutHold == 0);
        check(busy.overlaps == 0);
        check(busy.northboundEntries > 20);
        check(busy.entries - busy.northboundEntries > 40);
    }
};

auto tStreams = test("Junctions/crossingStreamsNeverOverlapWithoutASignal") = []
{
    for (auto stepSeconds: {1.0 / 60.0, 1.0 / 15.0, 0.1})
    {
        auto busy = BusyRun {Scene {crossing()}};
        busy.run(300.0, stepSeconds);

        check(busy.linesPassedWithoutHold == 0);
        check(busy.overlaps == 0);
        check(busy.entries > 60);
    }
};

auto tBrakes = test("Junctions/slowsForARedLine") = []
{
    auto scene = Scene {signalledCrossing()};
    scene.addBeforeLine(eastIn, 10.0);

    auto plan = scene.firstPlanAt(50.0);
    check(isNear(plan.room, 10.0));
    check(isNear(plan.speed, std::sqrt(5.7 * 10.0)));

    scene.time = 50.0;

    for (auto count = 0; count < 600; ++count)
        scene.step(1.0 / 60.0);

    check(isNear(scene.clearanceOf(0), 0.0, 0.05));
    check(scene.fleet[0].speed < 0.05);
    check(scene.fleet[0].holds.empty());
};

auto tYellow = test("Junctions/passesOnYellowOnlyWhenTooCloseToStop") = []
{
    constexpr auto yellow = 39.0;
    constexpr auto limit = cruisingSpeed * cruisingSpeed / 7.0;

    auto close = Scene {signalledCrossing()};
    close.addBeforeLine(eastIn, limit - 0.2);
    check(close.firstPlanAt(yellow).room == MotionPlan::unlimited);

    auto far = Scene {signalledCrossing()};
    far.addBeforeLine(eastIn, limit + 0.1);
    check(isNear(far.firstPlanAt(yellow).room, limit + 0.1));
};

auto tYellowStop = test("Junctions/whoeverStopsForYellowStaysAtTheLine") = []
{
    for (auto stepSeconds: {1.0 / 60.0, 1.0 / 30.0, 0.1})
    {
        auto scene = Scene {signalledCrossing()};
        scene.time = 38.0;
        scene.addBeforeLine(eastIn, 11.0);

        while (scene.time < 50.0)
            scene.step(stepSeconds);

        check(scene.fleet[0].holds.empty());
        check(isNear(scene.clearanceOf(0), 0.0, 0.05));
    }
};

auto tEmpty = test("Junctions/anEmptyJunctionWithoutASignalHoldsNobodyUp") = []
{
    auto scene = Scene {crossing()};
    scene.add(eastIn, 10.0);

    while (scene.fleet.size() > 0)
    {
        check(isNear(scene.fleet[0].speed, cruisingSpeed));
        scene.step(1.0 / 60.0);
        check(scene.time < 30.0);

        if (scene.time >= 30.0)
            break;
    }
};

auto tFirst = test("Junctions/theFirstAtTheLineGoesFirst") = []
{
    auto scene = Scene {crossing()};
    auto east = scene.addBeforeLine(eastIn, 0.1);
    auto north = scene.addBeforeLine(northIn, 0.2);

    scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
    check(scene.planOf(east).room == MotionPlan::unlimited);
    check(isNear(scene.planOf(north).room, 0.2));
    check(scene.fleet[east].holds.size() == 1);
    check(scene.fleet[north].holds.empty());
};

auto tOpposite = test("Junctions/oppositeWaysPassOnlyWithSpaceBetween") = []
{
    auto westboundRoom = [](float westboundZ)
    {
        auto scene = Scene {crossing(westboundZ)};
        auto east = scene.addBeforeLine(eastIn, 0.1);
        auto west = scene.addBeforeLine(westIn, 0.1);

        scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
        scene.planOf(east);
        return scene.planOf(west).room;
    };

    check(westboundRoom(-3.5f) == MotionPlan::unlimited);
    check(isNear(westboundRoom(-2.5f), 0.1));
};

auto tTurning = test("Junctions/aTurningCarBlocksTheOppositeWay") = []
{
    auto lanes = crossing();
    lanes[eastOut].path = {{100, 0}, {150, -50}};

    auto scene = Scene {lanes};
    auto east = scene.addBeforeLine(eastIn, 0.1);
    auto west = scene.addBeforeLine(westIn, 0.1);
    check(scene.graph[eastIn].turn == Turn::Left);

    scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
    scene.planOf(east);
    check(isNear(scene.planOf(west).room, 0.1));
};

// Its exit has room for three cars before the next line.
eacp::Vector<TrafficLane> shortExit()
{
    auto lanes = crossing();
    lanes[eastOut] = endingAt(withNext(laneAlong(2, {{100, 0}, {140, 0}}), 7), 2);
    lanes.add(laneAlong(7, {{140, 0}, {240, 0}}));
    return lanes;
}

auto tFullExit = test("Junctions/aFullExitKeepsACarAtTheLine") = []
{
    auto roomBehind = [](int numCarsInExit)
    {
        auto scene = Scene {shortExit()};
        auto car = scene.addBeforeLine(eastIn, 5.0);

        for (auto count = 0; count < numCarsInExit; ++count)
            scene.add(eastOut, 28.0 - 6.63 * count, 0.0);

        auto plan = MotionPlan {};
        scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
        scene.junctions.plan(scene.fleet, car, {}, plan);
        return plan.room;
    };

    check(roomBehind(2) == MotionPlan::unlimited);
    check(isNear(roomBehind(3), 5.0));
};

auto tLongExit =
    test("Junctions/aLongQueueOverSeveralRoadsEndsBeforeTheJunction") = []
{
    // The first car of the third road stands partly on the second.
    auto lanes = crossing();
    lanes[eastOut] = withNext(laneAlong(2, {{100, 0}, {160, 0}}), 7);
    lanes.add(withNext(laneAlong(7, {{160, 0}, {221, 0}}), 8));
    lanes.add(endingAt(withNext(laneAlong(8, {{221, 0}, {280, 0}}), 9), 2));
    lanes.add(laneAlong(9, {{280, 0}, {380, 0}}));

    auto scene = Scene {lanes};
    scene.addBeforeLine(*scene.graph.find(8), 0.0, 0.0);

    for (auto count = 0; count < 18000; ++count)
    {
        auto& waiting = scene.fleet.onRoad(eastIn);

        if (waiting.empty() || scene.fleet[waiting[0]].place.distance > 20.0)
            scene.add(eastIn, 3.0);

        scene.step(1.0 / 60.0);
    }

    auto isStandingInJunction = false;

    for (auto index = 0; index < scene.fleet.size(); ++index)
    {
        auto x = scene.graph.poseAt(scene.fleet[index].place).position.x;
        auto half = scene.lengthOf(index) * 0.5;
        isStandingInJunction |= x + half > 91.1 && x - half < 108.9;
    }

    check(!scene.fleet.onRoad(eastOut).empty());
    check(!isStandingInJunction);
};

auto tBlockedExit = test("Junctions/aQueueNeverStandsInTheJunction") = []
{
    auto scene = Scene {shortExit()};
    scene.addBeforeLine(eastOut, 0.0, 0.0);

    for (auto count = 0; count < 6; ++count)
        scene.add(eastIn, 80.0 - 12.0 * count);

    for (auto count = 0; count < 3600; ++count)
        scene.step(1.0 / 60.0);

    auto inExit = 0;
    auto isStandingInJunction = false;

    for (auto index = 0; index < scene.fleet.size(); ++index)
    {
        auto x = scene.graph.poseAt(scene.fleet[index].place).position.x;
        auto half = scene.lengthOf(index) * 0.5;
        inExit += x > 100.0;
        isStandingInJunction |= x + half > 91.1 && x - half < 108.9;
    }

    check(scene.fleet.size() == 7);
    check(inExit == 3);
    check(!isStandingInJunction);
    check(!scene.anyOverlap());

    scene.fleet.removeIf([](const Vehicle& vehicle)
                         { return vehicle.cruisingSpeed == 0.0; });

    for (auto count = 0; count < 3600; ++count)
        scene.step(1.0 / 60.0);

    check(scene.fleet.size() == 0);
};

auto tMedian = test("Junctions/waitsBeforeAShortMedianThatTurnsRed") = []
{
    auto lanes = signalledCrossing();
    lanes[eastOut] = withSignal(
        endingAt(withNext(laneAlong(2, {{100, 0}, {115, 0}}), 7), 2, 5.0), true);
    lanes.add(laneAlong(7, {{115, 0}, {215, 0}}));

    auto scene = Scene {lanes};
    scene.addBeforeLine(eastIn, 5.0);
    check(scene.firstPlanAt(30.0).room == MotionPlan::unlimited);
    check(isNear(scene.firstPlanAt(35.0).room, 5.0));
};

// Two junctions 10 m apart. Eastbound cars pass junction 1 then 2, westbound ones 2
// then 1, too close to each other to pass.
eacp::Vector<TrafficLane> splitCrossing()
{
    return {endingAt(withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2), 1, 5.0),
            endingAt(withNext(laneAlong(2, {{100, 0}, {110, 0}}), 3), 2, 5.0),
            laneAlong(3, {{110, 0}, {210, 0}}),
            endingAt(withNext(laneAlong(4, {{210, -2}, {110, -2}}), 5), 2, 5.0),
            endingAt(withNext(laneAlong(5, {{110, -2}, {100, -2}}), 6), 1, 5.0),
            laneAlong(6, {{100, -2}, {0, -2}})};
}

auto tSplit = test("Junctions/oppositeWaysNeverLockUpASplitCrossing") = []
{
    auto scene = Scene {splitCrossing()};
    scene.add(0, 50.0);
    scene.add(3, 50.0);

    while (scene.fleet.size() > 0 && scene.time < 60.0)
    {
        scene.step(1.0 / 60.0);
        check(!scene.anyOverlap());
    }

    check(scene.fleet.size() == 0);
};

auto tWhole = test("Junctions/aSplitCrossingIsTakenWholeAndLeftInParts") = []
{
    auto scene = Scene {splitCrossing()};
    scene.addBeforeLine(0, 0.1);
    scene.step(1.0 / 60.0);

    auto& car = scene.fleet[0];
    check(car.holds.size() == 2);
    check(car.holds[0].road == 0);
    check(car.holds[1].road == 1);

    while (car.holds.size() == 2 && scene.time < 20.0)
        scene.step(1.0 / 60.0);

    check(car.holds.size() == 1);
    check(car.holds[0].road == 1);

    while (car.holds.size() == 1 && scene.time < 20.0)
        scene.step(1.0 / 60.0);

    check(car.holds.empty());
};

auto tGiveWay = test("Junctions/aSteadyStreamLetsAWaitingCarIn") = []
{
    auto scene = Scene {crossing()};
    auto north = scene.addBeforeLine(northIn, 3.0, 0.1);
    scene.fleet[north].cruisingSpeed = cruisingSpeed;

    for (auto distance = 80.0; distance > 10.0; distance -= 14.0)
        scene.add(eastIn, distance);

    auto isWaiting = [&]
    {
        auto& waiting = scene.fleet.onRoad(northIn);
        return !waiting.empty() && scene.fleet[waiting[0]].holds.empty();
    };

    while (isWaiting() && scene.time < 120.0)
    {
        auto& stream = scene.fleet.onRoad(eastIn);

        if (stream.empty() || scene.fleet[stream[0]].place.distance > 16.0)
            scene.add(eastIn, 3.0);

        scene.step(1.0 / 60.0);
    }

    check(scene.time > 5.0);
    check(scene.time < 30.0);
};

auto tSpaceForSplit =
    test("Junctions/leavesSpaceForWhoeverWaitsLongerBeforeASplitCrossing") = []
{
    auto lanes = eacp::Vector<TrafficLane> {
        endingAt(withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2), 1, 5.0),
        endingAt(withNext(laneAlong(2, {{100, 0}, {110, 0}}), 3), 2, 5.0),
        endingAt(laneAlong(3, {{110, 0}, {150, 0}}), 3),
        endingAt(withNext(laneAlong(4, {{110, 100}, {110, 0}}), 3), 2)};

    auto roomBeside = [&](double secondsWaited)
    {
        auto scene = Scene {lanes};
        auto side = scene.addBeforeLine(3, 0.0, 0.0);
        auto waiting = scene.addBeforeLine(0, 0.0, 0.0);
        scene.fleet[side].secondsStanding = 20.0;
        scene.fleet[waiting].secondsStanding = secondsWaited;

        for (auto distance: {28.0, 21.37})
            scene.add(2, distance, 0.0);

        auto plan = MotionPlan {};
        scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
        scene.junctions.plan(scene.fleet, side, {}, plan);
        return plan.room;
    };

    check(roomBeside(10.0) == MotionPlan::unlimited);
    check(isNear(roomBeside(30.0), 0.0));
};

auto tSpaceBehindPlatoon =
    test("Junctions/aPlatoonLeavesSpaceForWhoeverWaitsBesideItsEmptyExit") = []
{
    auto lanes = eacp::Vector<TrafficLane> {
        endingAt(withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2), 1, 5.0),
        endingAt(withNext(laneAlong(2, {{100, 0}, {110, 0}}), 3), 2, 5.0),
        endingAt(laneAlong(3, {{110, 0}, {143, 0}}), 3),
        endingAt(withNext(laneAlong(4, {{110, 100}, {110, 0}}), 3), 2)};

    auto roomInPlatoon = [&](double secondsWaited, bool hasOthersInside)
    {
        auto scene = Scene {lanes};
        auto through = scene.addBeforeLine(0, 0.0, 0.0);
        auto side = scene.addBeforeLine(3, 0.0, 0.0);
        scene.fleet[side].secondsStanding = secondsWaited;

        if (hasOthersInside)
            for (auto distance: {9.0, 2.0})
                scene.add(1, distance, 0.0);

        auto plan = MotionPlan {};
        scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
        scene.junctions.plan(scene.fleet, through, {}, plan);
        return plan.room;
    };

    check(roomInPlatoon(0.0, true) == MotionPlan::unlimited);
    check(isNear(roomInPlatoon(30.0, true), 0.0));
    check(roomInPlatoon(30.0, false) == MotionPlan::unlimited);
};

auto tBend = test("Junctions/oppositeWaysThatConvergeInsideDoNotPass") = []
{
    auto lanes = crossing();
    lanes[eastOut].path = {{100, 0}, {110, -1.9f}, {200, -1.9f}};

    auto scene = Scene {lanes};
    auto east = scene.addBeforeLine(eastIn, 0.1);
    auto west = scene.addBeforeLine(westIn, 0.1);
    check(scene.graph[eastIn].turn == Turn::None);

    scene.junctions.beginStep(scene.fleet, 0.0, 1.0 / 60.0);
    scene.planOf(east);
    check(isNear(scene.planOf(west).room, 0.1));
};

auto tRemoved = test("Junctions/aHoldNeverOutlivesItsCar") = []
{
    constexpr auto insideTheJunction = -8.0;

    auto scene = Scene {crossing()};
    auto east = scene.addBeforeLine(eastIn, insideTheJunction, 0.0);
    auto north = scene.addBeforeLine(northIn, 0.1);

    for (auto count = 0; count < 600; ++count)
        scene.step(1.0 / 60.0);

    check(scene.fleet[east].holds.size() == 1);
    check(isNear(scene.clearanceOf(north), 0.0, 0.11));

    scene.fleet.removeIf([](const Vehicle& vehicle)
                         { return vehicle.place.road == eastIn; });
    check(scene.fleet.size() == 1);
    check(scene.firstPlanAt(0.0).room == MotionPlan::unlimited);
    check(scene.fleet[0].holds.size() == 1);
};

auto tReleased = test("Junctions/aHoldEndsOnceTheRearIsAcross") = []
{
    auto scene = Scene {crossing()};
    scene.addBeforeLine(eastIn, 0.1);
    scene.step(1.0 / 60.0);
    check(scene.fleet[0].holds.size() == 1);

    while (!scene.fleet[0].holds.empty() && scene.time < 20.0)
        scene.step(1.0 / 60.0);

    auto rear = scene.graph.poseAt(scene.fleet[0].place).position.x
                - scene.lengthOf(0) * 0.5;
    check(isNear(rear, 100.0 + stopDistance - 0.86, 0.3));
};
} // namespace JunctionsTests
