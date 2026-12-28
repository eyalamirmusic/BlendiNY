#include "TrafficSoak.h"

#include <blendiny/Traffic/Following.h>
#include <blendiny/Traffic/VehicleKinds.h>

#include <set>

using namespace nano;
using namespace blendiny::Traffic;

namespace MergesTests
{
using blendiny::World::ExtraLane;
using blendiny::World::PointXZ;
using blendiny::World::Tile;
using TrafficTests::directionCosine;
using TrafficTests::isNear;
using TrafficTests::isNearPoint;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;
using TrafficTests::withNext;
using Simulation = blendiny::Traffic::Traffic;
namespace World = blendiny::World;

constexpr auto laneSpacing = 3.2f;
constexpr auto step = Simulation::stepSeconds;

constexpr auto playerCarLength = 4.9;
constexpr auto playerCarWidth = 2.0;

// Two lanes along x, where the right one merges into the other in the third block.
struct TwoLanes
{
    static constexpr auto blockLength = 90.f;
    static constexpr auto mainMerge = 3;
    static inline const auto merge = ExtraLane::idFor(mainMerge, 1);

    static constexpr auto numBlocks = 6;
    static constexpr auto numBlocksWithTwoLanes = 3;

    static RoadGraph graph(bool hasSignals = true)
    {
        auto tile = Tile {};
        auto avenueLanes = World::AvenueLanes {};

        for (auto block = 0; block < numBlocks; ++block)
        {
            auto id = block + 1;
            auto start = block * blockLength;
            auto end = start + blockLength;
            auto lane = laneAlong(id, {{start, 0}, {end, 0}});
            lane.speed = 10.1f;
            lane.isCrosstown = true;
            lane.node = id;
            lane.hasSignal = hasSignals;
            lane.stopDistance = 9.f;

            if (id < numBlocks)
                lane.next = id + 1;

            tile.trafficLanes.add(lane);

            if (id > numBlocksWithTwoLanes)
                continue;

            auto extra = ExtraLane {};
            extra.mainLane = id;
            extra.slot = 1;
            extra.path = {{start, laneSpacing}, {end, laneSpacing}};

            if (id < numBlocksWithTwoLanes)
                extra.next = ExtraLane::idFor(id + 1, 1);

            avenueLanes.extraLanes.add(extra);
        }

        return RoadGraph {eacp::Vector<Tile> {tile}, avenueLanes};
    }
};

// The traffic as it comes by itself.
struct MergeScene
{
    explicit MergeScene(bool hasSignals = true)
        : graph(TwoLanes::graph(hasSignals))
        , traffic(graph, SoakCity::get().terrain)
        , mergeRoad(*graph.find(TwoLanes::merge))
        , mainRoad(*graph.find(TwoLanes::mainMerge))
    {
    }

    PlayerCar carAt(PointXZ position, double speed = 0.0) const
    {
        return {.position = position,
                .forward = {1.f, 0.f},
                .velocity = {(float) speed, 0.f},
                .length = playerCarLength,
                .width = playerCarWidth,
                .roadHeight = SoakCity::get().terrain.heightAt(position)};
    }

    void update()
    {
        time += step;
        traffic.update(viewer, time, step, playerCar);
        auto& cars = traffic.getAppearances();

        for (auto a = 0; a < cars.size(); ++a)
            for (auto b = a + 1; b < cars.size(); ++b)
                numOverlaps += TrafficTests::doOverlap(cars[a], cars[b]);

        for (auto& vehicle: traffic.getFleet())
        {
            auto& stood = standing[vehicle.number];
            stood = vehicle.speed < 0.1 ? stood + step : 0.0;
            longestStand = std::max(longestStand, stood);

            if (vehicle.place.road == mergeRoad && vehicle.isMerging)
                merged.insert(vehicle.number);

            if (vehicle.place.road == mainRoad && vehicle.place.distance > 78.0)
                passed.insert(vehicle.number);

            if (vehicle.place.road == mergeRoad && !vehicle.isMerging)
                numPastStart +=
                    vehicle.place.distance > *graph[mergeRoad].mergeStart + 0.01;
        }
    }

    void run(double seconds)
    {
        for (auto end = time + seconds; time < end;)
            update();
    }

    // Until a vehicle is that far along its way over.
    std::optional<int> runUntilMerging(double metres)
    {
        for (auto count = 0; count < 9000; ++count)
        {
            update();

            for (auto& vehicle: traffic.getFleet())
                if (vehicle.place.road == mergeRoad && vehicle.isMerging
                    && vehicle.place.distance
                           > *graph[mergeRoad].mergeStart + metres)
                    return vehicle.number;
        }

        return {};
    }

    const Vehicle* find(int number) const
    {
        for (auto& vehicle: traffic.getFleet())
            if (vehicle.number == number)
                return &vehicle;

        return nullptr;
    }

    RoadGraph graph;
    Simulation traffic;
    RoadIndex mergeRoad;
    RoadIndex mainRoad;

    // Far enough from where the vehicles appear.
    Viewer viewer {.position = {300.f, 60.f}};
    std::optional<PlayerCar> playerCar;
    double time = 0.0;
    int numOverlaps = 0;
    int numPastStart = 0;
    double longestStand = 0.0;
    std::map<int, double> standing;
    std::set<int> merged;
    std::set<int> passed;
};

auto tShape = test("Merges/theLaneMovesOverSmoothly") = []
{
    auto graph = TwoLanes::graph();
    auto roads = ActiveRoads::wholeCity(graph);
    auto index = *graph.find(TwoLanes::merge);
    auto& road = graph[index];

    // 7 m before the stop line.
    constexpr auto end = 180.f + 74.f;
    check(road.mergeStart.has_value() && isNear(*road.mergeStart, 44.0));
    check(road.successor == graph.find(TwoLanes::mainMerge));
    check(road.turn == Turn::Left);
    check(!road.node);
    check(graph[*road.successor].mergingRoads == eacp::Vector<RoadIndex> {index});
    check(isNearPoint(graph.poseAt({index, road.length}).position, {end, 0}));
    check(isNear(road.entryDistance, 74.0));

    auto place = RoadPlace {index, *road.mergeStart - 5.0};
    auto before = graph.poseAt(place);
    auto lowestCosine = 1.0;
    auto longestMove = 0.0;

    while (place.road == index || place.distance < 80.0)
    {
        place = roads.advance(place, 0.1);
        auto pose = graph.poseAt(place);
        lowestCosine = std::min(lowestCosine,
                                directionCosine(before.direction, pose.direction));
        longestMove =
            std::max(longestMove,
                     std::hypot((double) pose.position.x - before.position.x,
                                (double) pose.position.z - before.position.z));
        before = pose;
    }

    // Less than 0.4 degrees in every 0.1 m.
    check(lowestCosine > 0.99998);
    check(longestMove < 0.102);
};

// A new vehicle drives into each lane as soon as there is room for one.
struct FullLanes
{
    explicit FullLanes(bool hasSignals)
        : graph(TwoLanes::graph(hasSignals))
        , roads(ActiveRoads::wholeCity(graph))
        , fleet(graph)
        , junctions(roads)
        , merges(roads, SoakCity::get().terrain)
    {
    }

    void feed(RoadIndex road)
    {
        auto& onRoad = fleet.onRoad(road);

        if (!onRoad.empty() && fleet[onRoad.front()].place.distance < 20.0)
            return;

        auto vehicle = Vehicle {};
        vehicle.kind = drawVehicleKind(random, VehicleMix::Busy, {});
        vehicle.place = {road, 8.0};
        vehicle.cruisingSpeed = 8.0 + 2.5 * random.next();
        vehicle.speed = vehicle.cruisingSpeed;
        fleet.add(vehicle);
    }

    void update()
    {
        feed(*graph.find(1));
        feed(*graph.find(ExtraLane::idFor(1, 1)));
        junctions.beginStep(fleet, time, step);
        merges.beginStep(fleet, step);
        auto plans = eacp::Vector<MotionPlan> {};

        for (auto index = 0; index < fleet.size(); ++index)
        {
            auto leader = findLeader(fleet, roads, index);
            auto plan = planBehind(fleet[index], leader);
            merges.plan(fleet, index, plan);
            junctions.plan(fleet, index, leader, plan);
            plans.add(plan);
        }

        for (auto index = 0; index < fleet.size(); ++index)
            drive(fleet[index], plans[index], roads, step);

        auto hasLeft = [&](const Vehicle& vehicle)
        { return vehicle.place.distance >= graph[vehicle.place.road].length; };

        auto before = fleet.size();
        fleet.removeIf(hasLeft);
        numPassed += before - fleet.size();
        time += step;
        inspect();
    }

    void inspect()
    {
        auto cars = eacp::Vector<VehicleAppearance> {};

        for (auto& vehicle: fleet)
        {
            auto pose = graph.poseAt(vehicle.place);
            cars.add({.kind = vehicle.kind,
                      .position = pose.position,
                      .forward = pose.direction});
            longestStand = std::max(longestStand, vehicle.secondsStanding);

            if (vehicle.isMerging)
                merged.insert(vehicle.number);
        }

        for (auto a = 0; a < cars.size(); ++a)
            for (auto b = a + 1; b < cars.size(); ++b)
                numOverlaps += TrafficTests::doOverlap(cars[a], cars[b]);
    }

    void run(double seconds)
    {
        while (time < seconds)
            update();
    }

    RoadGraph graph;
    ActiveRoads roads;
    Fleet fleet;
    Junctions junctions;
    Merges merges;
    LaneRandom random {7};
    double time = 0.0;
    int numOverlaps = 0;
    int numPassed = 0;
    double longestStand = 0.0;
    std::set<int> merged;
};

auto tFull = test("Merges/twoFullLanesBecomeOne") = []
{
    auto lanes = FullLanes {true};
    lanes.run(5.0 * signalCycleSeconds);

    // 38 of 88 seconds are green, for one lane of cars 2.5 s apart.
    check(lanes.numOverlaps == 0);
    check(lanes.numPassed > 4 * 10);
    check(lanes.merged.size() > 4 * 4);
    check(lanes.longestStand < 1.5 * signalCycleSeconds);
};

auto tFree = test("Merges/fullLanesKeepFlowingWithoutSignals") = []
{
    auto lanes = FullLanes {false};
    lanes.run(2.0 * signalCycleSeconds);

    check(lanes.numOverlaps == 0);
    check(lanes.numPassed > 40);
    check(lanes.merged.size() > 20);
    check(lanes.longestStand < 30.0);
};

auto tCity = test("Merges/everyMergeOfTheCityHasSpaceBeforeTheLine") = []
{
    auto& graph = *SoakCity::get().graph;

    for (auto& road: graph.getRoads())
    {
        if (!road.mergeStart)
            continue;

        auto& target = graph[*road.successor];
        auto line = target.length - target.stopDistance;
        check(!road.predecessors.empty());
        check(!road.node);
        check(line - road.entryDistance > 6.9);
        check(road.length - *road.mergeStart > 20.0);
    }
};

// The two bend towards each other in the junction, where trucks would touch.
auto tNarrow = test("ExtraLanes/takeTurnsWhereTheyComeTooClose") = []
{
    auto& graph = *SoakCity::get().graph;
    auto numTakingTurns = 0;

    for (auto& road: graph.getRoads())
        for (auto other: road.conflicts)
            numTakingTurns += graph[other].stream == road.stream;

    auto main = graph.find(14169);
    auto extra = graph.find(ExtraLane::idFor(14169, 1));
    check(main && extra && graph[*main].conflicts.contains(*extra));
    check(numTakingTurns >= 2 && numTakingTurns < 20);
};

auto tSoak = test("Merges/theCitysMergesWorkWithoutAMistake") = []
{
    constexpr auto midtown = PointXZ {-700.f, -3900.f};
    auto& graph = *SoakCity::get().graph;

    auto metresAway = [&](const Road& road)
    {
        auto start = road.legs.front().start;
        return road.mergeStart ? std::hypot(start.x - midtown.x, start.z - midtown.z)
                               : std::numeric_limits<float>::max();
    };

    auto& nearest =
        *std::ranges::min_element(graph.getRoads(), std::less {}, metresAway);

    auto soak = TrafficSoak {};
    auto merged = std::set<int> {};

    while (soak.time < signalCycleSeconds)
    {
        soak.step(nearest.legs.front().start);

        for (auto& vehicle: soak.traffic.getFleet())
            if (vehicle.isMerging)
                merged.insert(vehicle.number);
    }

    check(merged.size() > 5);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
};

auto tSame = test("Merges/theSameCallsGiveTheSameCars") = []
{
    auto first = MergeScene {};
    auto second = MergeScene {};
    auto wereSame = true;

    for (auto count = 0; count < 3000; ++count)
    {
        first.update();
        second.update();
        wereSame = wereSame
                   && std::ranges::equal(first.traffic.getAppearances(),
                                         second.traffic.getAppearances(),
                                         [](auto& a, auto& b)
                                         {
                                             return a.position == b.position
                                                    && a.forward == b.forward
                                                    && a.indicator == b.indicator;
                                         });
    }

    check(!first.merged.empty());
    check(first.merged == second.merged);
    check(wereSame);
};

auto tParked = test("Merges/nobodyMovesOverIntoAParkedCar") = []
{
    auto scene = MergeScene {};
    scene.playerCar = scene.carAt({180.f + 60.f, 0.f});
    scene.run(1.5 * signalCycleSeconds);
    check(scene.merged.empty());
    check(scene.numOverlaps == 0);

    scene.playerCar = {};
    scene.run(signalCycleSeconds);
    check(!scene.merged.empty());
};

// Also when the car stands on the lane that ends, which leaves the other one free.
auto tParkedOnEnd = test("Merges/aCarAtTheEndOfTheLaneHoldsUpOnlyThatLane") = []
{
    auto scene = MergeScene {};
    scene.playerCar = scene.carAt({180.f + 55.f, laneSpacing});
    scene.run(3.0 * signalCycleSeconds);
    check(scene.merged.empty());
    check(scene.passed.size() > 10);
    check(scene.numOverlaps == 0);
};

auto tWalker = test("Merges/aCarStopsForSomeoneOnItsWayOver") = []
{
    auto scene = MergeScene {};
    auto number = scene.runUntilMerging(1.0);
    check(number.has_value());

    if (!number)
        return;

    // Steps onto the other lane once the car has begun to move over.
    auto person = PointXZ {180.f + 44.f + 24.f, 0.f};
    scene.viewer = {.position = person,
                    .eyeHeight = SoakCity::get().terrain.heightAt(person) + 1.6f,
                    .isOnFoot = true};
    scene.run(12.0);

    auto* car = scene.find(*number);
    check(car != nullptr);

    if (car == nullptr)
        return;

    auto pose = scene.graph.poseAt(car->place);
    auto gap = std::hypot((double) person.x - pose.position.x,
                          (double) person.z - pose.position.z)
               - car->size().length / 2.0;
    check(car->speed < 0.01);
    check(gap > 0.8 && gap < 3.0);
    check(scene.numOverlaps == 0);
};

auto tDisplaced = test("Merges/aCarKnockedBetweenTheLanesWaitsForAGap") = []
{
    auto scene = MergeScene {};
    auto number = std::optional<int> {};
    auto start = *scene.graph[scene.mergeRoad].mergeStart;

    for (auto count = 0; count < 9000 && !number; ++count)
    {
        scene.update();

        for (auto& vehicle: scene.traffic.getFleet())
            if (vehicle.place.road == scene.mergeRoad && !vehicle.isMerging
                && vehicle.place.distance > start - 13.0)
                number = vehicle.number;
    }

    check(number.has_value());

    if (!number)
        return;

    // A parked car keeps every gap shut, and the hit pushes past the start.
    scene.playerCar = scene.carAt({180.f + (float) start + 14.f, 0.f});
    auto pushed = scene.find(*number)->place.distance;

    for (auto count = 0; count < 60; ++count)
    {
        pushed = std::min(pushed + 0.5, start + 4.0);
        scene.traffic.displace(*number,
                               scene.carAt({180.f + (float) pushed, laneSpacing}));
        scene.update();
    }

    check(scene.traffic.findDisplaced(*number) != nullptr);
    check(!scene.traffic.rejoin(*number));

    // From just before the start, its next step would pass it.
    auto beforeStart =
        scene.carAt({180.f + (float) start - 0.05f, laneSpacing}, 9.0);

    for (auto count = 0; count < 10; ++count)
    {
        scene.traffic.displace(*number, beforeStart);
        scene.update();
    }

    check(scene.find(*number)->place.distance < start);
    check(!scene.traffic.rejoin(*number));

    scene.playerCar = {};
    auto isBack = false;

    for (auto count = 0; count < 3000 && !isBack; ++count)
    {
        scene.update();
        isBack = scene.traffic.rejoin(*number);
    }

    check(isBack);
};

auto tLamps = test("Merges/turnLampsBlinkOnTheWayToTheMerge") = []
{
    auto scene = MergeScene {};
    auto numLit = 0;
    auto numWrong = 0;
    auto numDark = 0;

    for (auto count = 0; count < 4000; ++count)
    {
        scene.update();

        for (auto index = 0; index < scene.traffic.getFleet().size(); ++index)
        {
            auto lamp = scene.traffic.getAppearances()[index].indicator;
            auto isMerging = scene.traffic.getFleet()[index].isMerging;
            numWrong += lamp == Turn::Right;
            numLit += isMerging && lamp == Turn::Left;
            numDark += isMerging && lamp == Turn::None;
        }
    }

    check(numWrong == 0);
    check(numLit > 100 && numDark > 100);
    check(numLit < 2 * numDark && numDark < 2 * numLit);
};
} // namespace MergesTests
