#include "Common.h"

#include <blendiny/Traffic/ActiveRoads.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace ActiveRoadsTests
{
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::withNext;

RoadGraph threeInARow()
{
    return graphOf({withNext(laneAlong(1, {{0, 0}, {10, 0}}), 2),
                    withNext(laneAlong(2, {{10, 0}, {30, 0}}), 3),
                    laneAlong(3, {{30, 0}, {60, 0}})});
}

auto tWalk = test("ActiveRoads/aWalkStopsAtEitherLimit") = []
{
    auto graph = threeInARow();
    auto roads = ActiveRoads::wholeCity(graph);
    auto all = roads.walk(0, 9, 1000.0);

    check(all.size() == 3);
    check(all[0].road == 0 && all[0].distance == 0.0);
    check(all[1].road == 1 && isNear(all[1].distance, 10.0));
    check(all[2].road == 2 && isNear(all[2].distance, 30.0));

    check(roads.walk(0, 1, 1000.0).size() == 2);
    check(roads.walk(0, 0, 1000.0).size() == 1);
    check(roads.walk(0, 9, 29.0).size() == 2);
    check(roads.walk(0, 9, 5.0).size() == 1);
};

auto tInactive = test("ActiveRoads/linksToInactiveRoadsAreAbsent") = []
{
    auto graph = threeInARow();
    auto roads = ActiveRoads {graph};
    check(!roads.isActive(0));

    roads.setActive(0, true);
    roads.setActive(1, true);
    check(roads.successor(0) == 1);
    check(!roads.successor(1));
    check(roads.walk(0, 9, 1000.0).size() == 2);

    check(!roads.hasPredecessor(0));
    check(roads.hasPredecessor(1));

    roads.setActive(0, false);
    check(!roads.hasPredecessor(1));
};

auto tLoop = test("ActiveRoads/aWalkAroundALoopEnds") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {10, 0}}), 2),
                          withNext(laneAlong(2, {{10, 0}, {10, 10}, {0, 0}}), 1)});
    auto roads = ActiveRoads::wholeCity(graph);

    check(roads.walk(0, 14, 1.0e9).size() == 15);
    check(roads.walk(0, 1000000, 184.0).size() < 20);
};
} // namespace ActiveRoadsTests
