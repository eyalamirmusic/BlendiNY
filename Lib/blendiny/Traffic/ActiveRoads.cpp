#include "ActiveRoads.h"

#include <algorithm>

namespace blendiny::Traffic
{
ActiveRoads::ActiveRoads(const RoadGraph& graphToUse)
    : graph(graphToUse)
    , active(graphToUse.getRoads().size())
{
}

ActiveRoads ActiveRoads::wholeCity(const RoadGraph& graph)
{
    auto roads = ActiveRoads {graph};
    roads.active.fill(true);
    return roads;
}

void ActiveRoads::setActive(RoadIndex road, bool shouldBeActive)
{
    active[road] = shouldBeActive;
}

std::optional<RoadIndex> ActiveRoads::successor(RoadIndex road) const
{
    auto next = graph[road].successor;

    if (!next || !isActive(*next))
        return {};

    return next;
}

bool ActiveRoads::hasPredecessor(RoadIndex road) const
{
    return std::ranges::any_of(graph[road].predecessors,
                               [this](auto other) { return isActive(other); });
}

bool ActiveRoads::hasJoiningRoad(RoadIndex road) const
{
    return std::ranges::any_of(graph[road].joiningRoads,
                               [this](auto other) { return isActive(other); });
}

RoadPlace ActiveRoads::advance(RoadPlace place, double metres) const
{
    place.distance += metres;

    while (place.distance >= graph[place.road].length)
    {
        auto next = successor(place.road);

        if (!next)
            break;

        place.distance -= graph[place.road].metresToSuccessor();
        place.road = *next;
    }

    return place;
}

eacp::Vector<RoadAhead>
    ActiveRoads::walk(RoadIndex road, int maxSuccessors, double maxDistance) const
{
    auto roads = eacp::Vector<RoadAhead> {{road, 0.0}};
    auto end = graph[road].length;

    while (roads.size() <= maxSuccessors && end < maxDistance)
    {
        auto [last, start] = roads.back();
        auto next = successor(last);

        if (!next)
            break;

        roads.add({*next, start + graph[last].metresToSuccessor()});
        end = roads.back().distance + graph[*next].length;
    }

    return roads;
}
} // namespace blendiny::Traffic
