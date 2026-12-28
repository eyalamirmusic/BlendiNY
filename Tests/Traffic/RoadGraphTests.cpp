#include "Common.h"

using namespace nano;
using namespace blendiny::Traffic;

namespace RoadGraphTests
{
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::isNearPoint;
using TrafficTests::laneAlong;
using TrafficTests::withNext;

auto tLegs = test("RoadGraph/legsLeaveOutRepeatedPoints") = []
{
    auto graph = graphOf({laneAlong(7, {{0, 0}, {10, 0}, {10.01f, 0}, {10, 5}})});
    auto& road = graph[0];

    check(road.id == 7);
    check(road.legs.size() == 2);
    check(isNear(road.length, 15.0));
    check(isNear(road.legs[1].distance, 10.0));
    check(isNearPoint(road.legs[1].direction, {0, 1}, 0.01));
};

auto tLinks = test("RoadGraph/aMissingNextLaneIsNoSuccessor") = []
{
    auto graph = graphOf({withNext(laneAlong(5, {{0, 0}, {10, 0}}), 9),
                          withNext(laneAlong(9, {{10, 0}, {20, 0}}), 77)});

    check(graph[0].successor == 1);
    check(graph[0].predecessors.empty());
    check(!graph[1].successor);
    check(graph[1].predecessors == eacp::Vector<RoadIndex> {0});
    check(graph.find(9) == 1);
    check(!graph.find(77));
};

auto tEasing = test("RoadGraph/directionEasesNearABendOnly") = []
{
    auto graph = graphOf({laneAlong(1, {{0, 0}, {10, 0}, {10, 10}})});
    auto halfway = (float) std::sqrt(0.5);

    check(isNearPoint(graph.poseAt({0, 0.0}).direction, {1, 0}));
    check(isNearPoint(graph.poseAt({0, 7.6}).direction, {1, 0}));
    check(isNearPoint(graph.poseAt({0, 10.0}).direction, {halfway, halfway}));
    check(isNearPoint(graph.poseAt({0, 12.4}).direction, {0, 1}));
    check(isNearPoint(graph.poseAt({0, 12.4}).position, {10, 2.4f}));
};

auto tShortLegs = test("RoadGraph/directionHasNoJumpAroundAShortLeg") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {10, 0}}), 2),
                          withNext(laneAlong(2, {{10, 0}, {10.6f, 0.6f}}), 3),
                          laneAlong(3, {{10.6f, 0.6f}, {10.6f, 10}})});

    for (auto road: {0, 1})
    {
        auto before = graph.poseAt({road, graph[road].length - 0.0001});
        auto after = graph.poseAt({road + 1, 0.0001});
        check(isNearPoint(before.direction, after.direction));
    }
};

auto tOffRoad = test("RoadGraph/aDistanceOffTheRoadIsItsNearestEnd") = []
{
    auto graph = graphOf({laneAlong(1, {{0, 0}, {10, 0}})});

    check(isNearPoint(graph.poseAt({0, -3.0}).position, {0, 0}));
    check(isNearPoint(graph.poseAt({0, 13.0}).position, {10, 0}));
};

auto tTurns = test("RoadGraph/aBendAtAJunctionIsATurn") = []
{
    auto turnTowards = [](blendiny::World::PointXZ end, bool hasNode)
    {
        auto lane = withNext(laneAlong(1, {{0, 0}, {10, 0}}), 2);

        if (hasNode)
            lane.node = 4;

        return graphOf({lane, laneAlong(2, {{10, 0}, end})})[0].turn;
    };

    check(turnTowards({20, 10}, true) == Turn::Right);
    check(turnTowards({20, -10}, true) == Turn::Left);
    check(turnTowards({20, 1}, true) == Turn::None);
    check(turnTowards({20, 10}, false) == Turn::None);
};
} // namespace RoadGraphTests
