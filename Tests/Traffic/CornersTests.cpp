#include "TrafficSoak.h"

#include <blendiny/Traffic/Following.h>
#include <blendiny/Traffic/Indicators.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace CornersTests
{
using blendiny::World::PointXZ;
using blendiny::World::Tile;
using blendiny::World::TrafficLane;
using TrafficTests::directionCosine;
using TrafficTests::isNear;
using TrafficTests::isNearPoint;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;
using TrafficTests::withNext;
namespace World = blendiny::World;

constexpr auto corneringSpeed = 4.9;

// Lane 1 runs along x and turns right into lane 3, where lane 2 leads to.
eacp::Vector<TrafficLane> twoStreets()
{
    auto turning = laneAlong(1, {{0, 0}, {100, 0}});
    turning.node = 5;
    turning.stopDistance = 12.f;

    auto straight = withNext(laneAlong(2, {{100, -80}, {100, 0}}), 3);
    straight.node = 5;
    straight.stopDistance = 12.f;

    return {turning, straight, laneAlong(3, {{100, 0}, {100, 200}})};
}

World::AvenueLanes rightTurn()
{
    auto corner = World::LaneCorner {};
    corner.lane = 1;
    corner.next = 3;
    corner.side = World::TurnSide::Right;
    corner.entryDistance = 10.f;
    corner.path = {{90, 0}, {93.8f, 0.8f}, {97.1f, 2.9f}, {99.2f, 6.2f}, {100, 10}};

    auto lanes = World::AvenueLanes {};
    lanes.corners.add(corner);
    return lanes;
}

RoadGraph graphWith(const World::AvenueLanes& avenueLanes)
{
    auto tile = Tile {};
    tile.trafficLanes = twoStreets();
    return RoadGraph {eacp::Vector<Tile> {tile}, avenueLanes};
}

auto tCorner = test("Corners/aCornerBendsTheLaneIntoTheOtherStreet") = []
{
    auto graph = graphWith(rightTurn());
    auto& road = graph[0];

    check(road.successor == 2);
    check(road.joinsSuccessor);
    check(road.turn == Turn::Right);
    check(isNear(*road.cornerStart, 90.0));
    check(isNear(road.entryDistance, 10.0));
    check(isNear(road.length - road.stopDistance, 88.0));
    check(isNearPoint(road.laneEnd, {100, 0}));
    check(isNearPoint(graph.poseAt({0, road.length}).position, {100, 10}));
    check(graph[2].predecessors == eacp::Vector<RoadIndex> {1});
    check(graph[2].joiningRoads == eacp::Vector<RoadIndex> {0});
};

auto tEntry = test("Corners/carsGoOnFromWhereTheCornerEnds") = []
{
    auto graph = graphWith(rightTurn());
    auto roads = ActiveRoads::wholeCity(graph);
    auto length = graph[0].length;

    auto place = roads.advance({0, length - 1.0}, 3.0);
    check(place.road == 2);
    check(isNear(place.distance, 12.0));

    auto ahead = roads.walk(0, 3, 1000.0);
    check(ahead.size() == 2);
    check(isNear(ahead[1].distance, length - 10.0));
};

auto tRules = test("Corners/rulesCloseStraightenAndRelinkLanes") = []
{
    auto lanes = World::AvenueLanes {};
    lanes.rules.add({.lane = 2, .isClosed = true});
    lanes.rules.add({.lane = 1, .end = World::LaneEnd {-8, 6.f}, .next = 3});
    auto graph = graphWith(lanes);

    check(graph.getRoads().size() == 2);
    check(!graph.find(2));
    check(graph[0].successor == 1);
    check(!graph[0].joinsSuccessor);
    check(graph[0].node == -8);
    check(isNear(graph[0].stopDistance, 6.0));

    auto closed = rightTurn();
    closed.rules.add({.lane = 3, .isClosed = true});
    check(!graphWith(closed)[0].cornerStart);
};

auto tSoho = test("Corners/aLaneThatLeadsIntoSohoStaysStraight") = []
{
    constexpr auto lane = 93007;
    auto tile = Tile {};
    tile.trafficLanes = twoStreets();
    tile.trafficLanes[0].next = lane;
    tile.trafficLanes.add(laneAlong(lane, {{100, 0}, {200, 0}}));

    auto graph = RoadGraph {eacp::Vector<Tile> {tile}, rightTurn()};
    check(!graph[0].cornerStart);
    check(graph[0].successor == 3);
};

World::ExtraLane besideLane(int mainLane, PointXZ start, PointXZ end)
{
    auto extra = World::ExtraLane {};
    extra.mainLane = mainLane;
    extra.slot = 1;
    extra.path = {start, end};
    return extra;
}

auto tExtra = test("ExtraLanes/onlyThoseThatLeadSomewhereAreUsed") = []
{
    auto lanes = World::AvenueLanes {};
    auto first = besideLane(2, {103, -80}, {103, 0});
    first.next = World::ExtraLane::idFor(3, 1);
    lanes.extraLanes = {first, besideLane(3, {103, 0}, {103, 200})};

    auto graph = graphWith(lanes);
    check(graph.getRoads().size() == 5);

    auto& road = graph[*graph.find(World::ExtraLane::idFor(2, 1))];
    check(road.stream == 2);
    check(road.node == 5);
    check(isNear(road.stopDistance, 12.0));
    check(road.successor == graph.find(World::ExtraLane::idFor(3, 1)));

    lanes.extraLanes = {besideLane(2, {103, -80}, {103, 0})};
    check(graphWith(lanes).getRoads().size() == 3);
};

auto tCityExtra = test("ExtraLanes/mostOfTheCitysLeadSomewhere") = []
{
    auto& roads = SoakCity::get().graph->getRoads();
    auto isExtra = [](const Road& road) { return road.id < 0; };
    auto merges = [](const Road& road) { return road.mergeStart.has_value(); };

    // SoHo adds 25 lanes and the twin at its fork, and two merges in place of one.
    check(std::ranges::count_if(roads, isExtra) == 2743 + 26);
    check(std::ranges::count_if(roads, merges) == 245 + 1);
};

auto tSpeed = test("Corners/carsSlowDownForACornerAndLeaveItFaster") = []
{
    constexpr auto step = 1.0 / 30.0;
    auto graph = graphWith(rightTurn());
    auto roads = ActiveRoads::wholeCity(graph);
    auto vehicle = Vehicle {};
    vehicle.cruisingSpeed = 11.0;
    vehicle.speed = 11.0;
    vehicle.place = {0, 20.0};

    auto fastest = 0.0;
    auto slowest = 100.0;
    auto hardestBraking = 0.0;

    while (vehicle.place.road != 2 || vehicle.place.distance < 60.0)
    {
        auto plan = planBehind(vehicle, {});
        limitForCorner(plan, vehicle, roads);
        auto before = vehicle.speed;
        drive(vehicle, plan, roads, step);
        hardestBraking = std::max(hardestBraking, (before - vehicle.speed) / step);

        if (vehicle.place.road == 0
            && vehicle.place.distance >= *graph[0].cornerStart)
        {
            fastest = std::max(fastest, vehicle.speed);
            slowest = std::min(slowest, vehicle.speed);
        }
    }

    check(fastest < corneringSpeed + 0.15);
    check(slowest > corneringSpeed - 0.05);
    check(hardestBraking < 3.0);
    check(vehicle.speed > 10.0);
};

auto tLamps = test("Corners/indicatorsBlinkFromBeforeTheCornerToItsEnd") = []
{
    auto graph = graphWith(rightTurn());
    auto roads = ActiveRoads::wholeCity(graph);

    auto countLit = [&](RoadPlace place)
    {
        auto vehicle = Vehicle {};
        vehicle.place = place;
        auto numLit = 0;

        for (auto time = 0; time < 1000; ++time)
            numLit += litIndicatorOf(vehicle, roads, time * 0.01) == Turn::Right;

        return numLit;
    };

    auto corner = *graph[0].cornerStart;
    check(countLit({0, corner - 40.0}) == 0);
    check(countLit({0, corner - 32.0}) > 400);
    check(countLit({0, graph[0].length - 0.1}) > 400);
    check(countLit({2, 10.1}) == 0);
};

auto tCity = test("Corners/everyCornerOfTheCityIsSmooth") = []
{
    constexpr auto step = 0.05;
    auto& graph = *SoakCity::get().graph;
    auto roads = ActiveRoads::wholeCity(graph);
    auto numCorners = 0;
    auto longestMove = 0.0;
    auto lowestCosine = 1.0;

    for (auto index = 0; index < graph.getRoads().size(); ++index)
    {
        auto& road = graph[index];

        if (!road.cornerStart)
            continue;

        ++numCorners;
        check(road.successor.has_value());
        check(road.node.has_value());
        check(road.turn != Turn::None);

        auto start = RoadPlace {index, *road.cornerStart - 3.0};
        auto metres = road.length - *road.cornerStart + 6.0;
        auto before = graph.poseAt(start);

        for (auto moved = step; moved < metres; moved += step)
        {
            auto pose = graph.poseAt(roads.advance(start, moved));
            longestMove =
                std::max(longestMove,
                         std::hypot((double) pose.position.x - before.position.x,
                                    (double) pose.position.z - before.position.z));
            lowestCosine = std::min(
                lowestCosine, directionCosine(before.direction, pose.direction));
            before = pose;
        }
    }

    // SoHo's lanes go straight on from two of the archive's 432, and add two.
    check(numCorners == 432);
    check(longestMove < step + 0.03);
    check(lowestCosine > 0.998);
};

auto tSoak = test("Corners/carsTurnWithoutAMistake") = []
{
    auto soak = TrafficSoak {};
    soak.stayAt({-602.f, -892.f}, 2.0 * signalCycleSeconds);

    check(soak.numTurns() > 20);
    check(soak.fastestInCorner < corneringSpeed + 0.3);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
};
} // namespace CornersTests
