#include "DrivingScene.h"
#include "TrafficSoak.h"

using namespace nano;
using namespace blendiny::Traffic;

namespace CrossingsTests
{
using blendiny::World::PointXZ;
using blendiny::World::TrafficLane;
using TrafficTests::DrivingScene;
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;
using TrafficTests::withNext;

constexpr auto east = 0;
constexpr auto north = 2;

TrafficLane withJunction(TrafficLane lane, int node, double stopDistance)
{
    lane.node = node;
    lane.stopDistance = (float) stopDistance;
    return lane;
}

// Two streets that cross at (100, 0), and end there as the city's do.
eacp::Vector<TrafficLane> crossingStreets()
{
    return {withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2),
            laneAlong(2, {{100, 0}, {200, 0}}),
            withNext(laneAlong(3, {{100, 100}, {100, 0}}), 4),
            laneAlong(4, {{100, 0}, {100, -100}})};
}

bool conflict(const RoadGraph& graph, RoadIndex a, RoadIndex b)
{
    return graph[a].conflicts == eacp::Vector<RoadIndex> {b}
           && graph[b].conflicts == eacp::Vector<RoadIndex> {a};
}

bool hasNoConflicts(const RoadGraph& graph)
{
    return std::ranges::all_of(
        graph.getRoads(), [](const Road& road) { return road.conflicts.empty(); });
}

struct Outcome
{
    int numPassed = 0;
    bool hadOverlap = false;
};

// A steady stream into both streets.
Outcome driveBothStreets(const eacp::Vector<TrafficLane>& lanes)
{
    auto scene = DrivingScene {lanes};
    auto outcome = Outcome {};

    auto feed = [&](RoadIndex road)
    {
        auto& waiting = scene.fleet.onRoad(road);

        if (waiting.empty() || scene.fleet[waiting[0]].place.distance > 30.0)
            scene.add(road, 3.0);
    };

    while (scene.time < 300.0)
    {
        feed(east);
        feed(north);
        auto before = scene.fleet.size();
        scene.step(0.1);
        outcome.numPassed += before - scene.fleet.size();
        outcome.hadOverlap = outcome.hadOverlap || scene.anyOverlap();
    }

    return outcome;
}

auto tNew = test("Crossings/roadsWithoutAJunctionTakeTurns") = []
{
    auto graph = graphOf(crossingStreets());

    check(conflict(graph, east, north));
    check(graph[east].node && graph[north].node);
    check(graph[east].node != graph[north].node);
    check(graph[east].stopDistance > 2.0 && graph[east].stopDistance < 4.0);
    check(graph[east].clearDistance > 2.0 && graph[east].clearDistance < 4.0);

    auto outcome = driveBothStreets(crossingStreets());
    check(outcome.numPassed > 60);
    check(!outcome.hadOverlap);
};

auto tSeparate = test("Crossings/separateJunctionsAreEnteredInTurn") = []
{
    auto lanes = crossingStreets();
    lanes[east] = withJunction(lanes[east], 1, 9.0);
    lanes[north] = withJunction(lanes[north], 2, 9.0);
    auto graph = graphOf(lanes);

    check(conflict(graph, east, north));
    check(graph[east].node == 1 && graph[north].node == 2);
    check(isNear(graph[east].stopDistance, 9.0));

    auto outcome = driveBothStreets(lanes);
    check(outcome.numPassed > 60);
    check(!outcome.hadOverlap);
};

auto tLine = test("Crossings/aLineTooCloseMovesBack") = []
{
    auto lanes = crossingStreets();
    lanes[east] = withJunction(laneAlong(1, {{0, 0}, {110, 0}}), 1, 9.0);
    lanes[east].next = 2;
    lanes[1] = laneAlong(2, {{110, 0}, {200, 0}});
    lanes[north] = withJunction(lanes[north], 1, 9.0);
    auto graph = graphOf(lanes);

    check(graph[east].node == 1);
    check(graph[east].stopDistance > 12.0 && graph[east].stopDistance < 14.0);
    check(isNear(graph[north].stopDistance, 9.0));
    check(!driveBothStreets(lanes).hadOverlap);
};

auto tShared = test("Crossings/aSharedJunctionStaysAsItIs") = []
{
    auto lanes = crossingStreets();
    lanes[east] = withJunction(lanes[east], 1, 9.0);
    lanes[north] = withJunction(lanes[north], 1, 9.0);
    auto graph = graphOf(lanes);

    check(hasNoConflicts(graph));
    check(isNear(graph[east].stopDistance, 9.0));
    check(isNear(graph[east].clearDistance, 9.0));
};

auto tStart = test("Crossings/aRoadThatBeginsThereMeetsNobody") = []
{
    auto lanes = crossingStreets();
    lanes[north].next = {};
    lanes[north].path = {{100, 100}, {100, 50}};

    check(hasNoConflicts(graphOf(lanes)));
};

auto tSideBySide = test("Crossings/lanesOnTopOfEachOtherAreLeftAlone") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2),
                          laneAlong(2, {{100, 0}, {200, 0}}),
                          withNext(laneAlong(3, {{0, 1}, {90, 1}}), 4),
                          laneAlong(4, {{90, 1}, {200, 1}})});

    check(hasNoConflicts(graph));
    check(!graph[0].node);
};

auto tCity = test("Crossings/areFoundAllOverTheCity") = []
{
    auto& graph = *SoakCity::get().graph;
    auto numConflicts = 0;
    auto numNewJunctions = 0;
    auto numLinesOffTheRoad = 0;

    for (auto& road: graph.getRoads())
    {
        numConflicts += road.conflicts.size();

        if (!road.node || *road.node >= 0)
            continue;

        ++numNewJunctions;
        numLinesOffTheRoad +=
            road.stopDistance < 0.0 || road.stopDistance > road.length + 0.001;
    }

    check(numConflicts > 2 * 450 && numConflicts < 2 * 510);
    check(numNewJunctions > 105 && numNewJunctions < 130);
    check(numLinesOffTheRoad == 0);
};

// Frederick Douglass Boulevard crosses St Nicholas Avenue between two junctions.
auto tHarlem = test("Crossings/noCarsMeetWhereTwoAvenuesCross") = []
{
    constexpr auto reach = 150.0;
    auto soak = TrafficSoak {reach};
    soak.stayAt({-1654.f, -10179.f}, 2.0 * signalCycleSeconds);

    check(soak.numLinesPassed > 200);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.jams.empty());
};
} // namespace CrossingsTests
