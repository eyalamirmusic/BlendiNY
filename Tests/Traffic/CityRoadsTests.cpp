#include "Common.h"

#include <blendiny/Traffic/ActiveRoads.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>

using namespace nano;
using namespace blendiny::Traffic;

namespace CityRoadsTests
{
const RoadGraph& cityGraph()
{
    static const auto graph =
        RoadGraph {blendiny::World::TileArchive::embedded().loadAll()};
    return graph;
}

auto tCounts = test("CityRoads/formSeparateChains") = []
{
    auto& roads = cityGraph().getRoads();
    auto numLast = 0;
    auto numFirst = 0;
    auto numJoined = 0;
    auto numTurns = 0;
    auto metres = 0.0;

    for (auto& road: roads)
    {
        numLast += !road.successor;
        numFirst += road.predecessors.empty();
        numJoined += road.predecessors.size() > 1;
        numTurns += road.turn != Turn::None;
        metres += road.length;
    }

    check(roads.size() == 16021);
    check(numLast == 2278);
    check(numFirst == 2278);
    check(numJoined == 0);
    check(numTurns == 127);
    check(std::lround(metres / 1000.0) == 1089);
};

auto tContinuous = test("CityRoads/directionIsContinuousAcrossEveryLink") = []
{
    constexpr auto step = 0.0001;
    auto& graph = cityGraph();
    auto lowestCosine = 1.0;
    auto widestGap = 0.0;

    for (auto index = 0; index < graph.getRoads().size(); ++index)
    {
        auto& road = graph[index];

        if (!road.successor)
            continue;

        auto before = graph.poseAt({index, road.length - step});
        auto after = graph.poseAt({*road.successor, step});

        lowestCosine = std::min(
            lowestCosine,
            TrafficTests::directionCosine(before.direction, after.direction));
        widestGap =
            std::max(widestGap,
                     std::hypot((double) after.position.x - before.position.x,
                                (double) after.position.z - before.position.z));
    }

    check(lowestCosine > 0.99999);
    check(widestGap < 0.1);
};

bool isInLoop(const RoadGraph& graph, RoadIndex start)
{
    auto road = graph[start].successor;

    for (auto count = 0; road && count < graph.getRoads().size(); ++count)
    {
        if (*road == start)
            return true;

        road = graph[*road].successor;
    }

    return false;
}

auto tLoops = test("CityRoads/aWalkAlongEveryLoopEnds") = []
{
    auto& graph = cityGraph();
    auto roads = ActiveRoads::wholeCity(graph);
    auto numInLoops = 0;

    for (auto index = 0; index < graph.getRoads().size(); ++index)
    {
        if (!isInLoop(graph, index))
            continue;

        ++numInLoops;
        check(roads.walk(index, 100, 1.0e9).size() == 101);

        auto last = roads.walk(index, 1000000, 635.0).back();
        check(last.distance < 635.0);
        check(last.distance + graph[last.road].length >= 635.0);
    }

    check(numInLoops == 14);
};
} // namespace CityRoadsTests
