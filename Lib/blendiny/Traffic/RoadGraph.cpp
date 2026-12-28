#include "RoadGraph.h"

#include "Crossings.h"
#include "DrivenLanes.h"
#include "PlayerCar.h"
#include "RoadLegs.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto easingDistance = 2.36;

// Between them, a change of direction from 20 to 81 degrees.
constexpr auto sharpestTurnCosine = 0.15;
constexpr auto slightestTurnCosine = 0.942;

double dot(World::PointXZ a, World::PointXZ b)
{
    return (double) a.x * b.x + (double) a.z * b.z;
}

// Positive when `b` points to the right of `a`.
double cross(World::PointXZ a, World::PointXZ b)
{
    return (double) a.x * b.z - (double) a.z * b.x;
}

Turn turnBetween(World::PointXZ from, World::PointXZ to)
{
    auto cosine = dot(from, to);

    if (cosine <= sharpestTurnCosine || cosine >= slightestTurnCosine)
        return Turn::None;

    return cross(from, to) > 0.0 ? Turn::Right : Turn::Left;
}

int legAt(const Road& road, double distance)
{
    auto startsBefore = [](const Leg& leg, double value)
    { return leg.distance < value; };

    auto after =
        std::lower_bound(road.legs.begin(), road.legs.end(), distance, startsBefore);

    return std::max(0, (int) (after - road.legs.begin()) - 1);
}

// Turns a leg's direction halfway to its neighbour's where they meet, and less
// before that. Easing over the whole of a short leg, and no more, leaves its other
// end alone.
struct Easing
{
    explicit Easing(const Leg& legToUse)
        : leg(legToUse)
        , width(std::min(easingDistance, legToUse.length))
        , x(legToUse.direction.x)
        , z(legToUse.direction.z)
    {
    }

    void easeTowards(const Leg* neighbour, double distance)
    {
        if (neighbour)
            easeTowards(neighbour->direction, 0.5, distance);
    }

    // Takes over that share of the difference where the distance is zero.
    void easeTowards(World::PointXZ direction, double most, double distance)
    {
        if (distance >= width)
            return;

        auto share = most * (1.0 - distance / width);
        x += ((double) direction.x - leg.direction.x) * share;
        z += ((double) direction.z - leg.direction.z) * share;
    }

    World::PointXZ direction() const
    {
        auto length = std::hypot(x, z);

        if (length < 1.0e-6)
            return leg.direction;

        return {(float) (x / length), (float) (z / length)};
    }

    const Leg& leg;
    double width;
    double x;
    double z;
};
} // namespace

RoadGraph::RoadGraph(const eacp::Vector<World::Tile>& tiles,
                     const World::AvenueLanes& avenueLanes)
{
    auto lanes = drivenLanesOf(tiles, avenueLanes);
    auto nextIds = eacp::Vector<std::pair<int, int>> {};

    auto merges = eacp::Vector<std::pair<int, int>> {};

    for (auto& driven: lanes)
    {
        auto& [lane, tile, mainLane, corner, mergesInto] = driven;

        if (mergesInto)
            merges.add({lane.id, *mergesInto});

        auto road = roadFrom(driven);
        auto turns = corner && !road.legs.empty() && turnAtCorner(road, *corner);

        if (turns)
            road.entryDistance = corner->entryDistance;

        if (turns || lane.next)
            nextIds.add({lane.id, turns ? corner->next : *lane.next});

        add(std::move(road));
    }

    for (auto [id, next]: nextIds)
    {
        auto from = find(id);
        auto to = find(next);

        if (from && to)
            connect(*from, *to);
    }

    for (auto& way: avenueLanes.forks)
    {
        auto first = find(way.lane);
        auto second = find(way.twinId());

        if (first && second)
            fork(*first, *second);
    }

    for (auto [id, target]: merges)
        merge(*find(id), *find(target));

    separateCrossingRoads(roads);

    for (auto [id, target]: merges)
        moveOver(roads[*find(id)], roads[*find(target)]);

    separateNarrowLanes();
}

void RoadGraph::separateNarrowLanes()
{
    constexpr auto metresAfterRoad = 8.0;
    constexpr auto leastCosine = 0.9999;
    auto active = ActiveRoads::wholeCity(*this);

    auto bends = [&](RoadIndex index)
    {
        auto& road = roads[index];
        auto line = road.length - road.stopDistance;
        auto straight = road.legs[legAt(road, line)].direction;

        auto turnsAside = [&](const Leg& leg)
        { return dot(leg.direction, straight) < leastCosine; };

        auto isPastLine = [&](const Leg& leg)
        { return leg.distance + leg.length > line && turnsAside(leg); };

        auto isNear = [&](const Leg& leg)
        { return leg.distance < metresAfterRoad && turnsAside(leg); };

        return std::ranges::any_of(road.legs, isPastLine)
               || (road.successor
                   && std::ranges::any_of(roads[*road.successor].legs, isNear));
    };

    for (auto index = 0; index < roads.size(); ++index)
    {
        auto& road = roads[index];
        auto beside = find(road.stream);

        if (!beside || *beside == index || road.twin == beside || !road.node
            || !roads[*beside].node || roads[*beside].cornerStart
            || (!bends(index) && !bends(*beside))
            || !doTrucksTouch(active, index, *beside))
            continue;

        roads[index].conflicts.add(*beside);
        roads[*beside].conflicts.add(index);
    }
}

// Side by side at the junction that both roads lead to.
bool RoadGraph::doTrucksTouch(const ActiveRoads& active,
                              RoadIndex a,
                              RoadIndex b) const
{
    constexpr auto truck = VehicleShell::BoxTruck;
    constexpr auto sampleSpacing = 1.0;
    auto size = sizeOf(truck);
    auto end = roads[a].length + size.length;

    for (auto distance = roads[a].length - roads[a].stopDistance; distance < end;
         distance += sampleSpacing)
    {
        auto pose = poseAt(active.advance({a, distance}, 0.0));

        for (auto shift = -size.length; shift < size.length; shift += sampleSpacing)
        {
            auto other = poseAt(active.advance({b, distance + shift}, 0.0));
            auto body = PlayerCar {.position = other.position,
                                   .forward = other.direction,
                                   .velocity = {},
                                   .length = size.length,
                                   .width = size.width};

            if (isInTheWay(body, pose, size))
                return true;
        }
    }

    return false;
}

void RoadGraph::merge(RoadIndex from, RoadIndex to)
{
    auto& road = roads[from];
    moveOver(road, roads[to]);
    road.successor = to;
    road.joinsSuccessor = true;
    roads[to].mergingRoads.add(from);
}

void RoadGraph::fork(RoadIndex first, RoadIndex second)
{
    roads[first].twin = second;
    roads[second].twin = first;
    roads[second].isSecondTwin = true;
    roads[second].predecessors = roads[first].predecessors;

    auto firstWay = roads[first].successor;
    auto secondWay = roads[second].successor;

    if (firstWay && secondWay)
    {
        roads[*firstWay].startsBeside = secondWay;
        roads[*secondWay].startsBeside = firstWay;
    }
}

RoadIndex RoadGraph::wayOf(int vehicleNumber, RoadIndex road) const
{
    constexpr auto shareOfSecondWay = 0.53;
    constexpr auto goldenRatio = 0.6180339887498949;

    if (!roads[road].twin || roads[road].isSecondTwin)
        return road;

    auto wholePart = 0.0;
    auto place = std::modf(vehicleNumber * goldenRatio, &wholePart);
    return place < shareOfSecondWay ? *roads[road].twin : road;
}

void RoadGraph::add(Road road)
{
    if (road.legs.empty())
        return;

    indicesById[road.id] = roads.size();
    roads.add(std::move(road));
}

void RoadGraph::connect(RoadIndex from, RoadIndex to)
{
    auto& road = roads[from];
    auto& successor = roads[to];
    road.successor = to;
    road.joinsSuccessor = road.cornerStart || !successor.predecessors.empty();
    (road.joinsSuccessor ? successor.joiningRoads : successor.predecessors)
        .add(from);

    if (road.node && !road.cornerStart)
        road.turn = turnBetween(road.legs.back().direction,
                                successor.legs.front().direction);
}

std::optional<RoadIndex> RoadGraph::find(int id) const
{
    auto found = indicesById.find(id);

    if (found == indicesById.end())
        return {};

    return found->second;
}

const Leg* RoadGraph::legBefore(const Road& road, int leg) const
{
    if (leg > 0)
        return &road.legs[leg - 1];

    if (road.predecessors.empty())
        return nullptr;

    return &roads[road.predecessors.front()].legs.back();
}

const Leg* RoadGraph::legAfter(const Road& road, int leg) const
{
    if (leg + 1 < road.legs.size())
        return &road.legs[leg + 1];

    if (!road.successor || road.joinsSuccessor)
        return nullptr;

    return &roads[*road.successor].legs.front();
}

RoadPose RoadGraph::poseAt(RoadPlace place) const
{
    auto& road = roads[place.road];
    auto distance = std::clamp(place.distance, 0.0, road.length);
    auto index = legAt(road, distance);
    auto& leg = road.legs[index];
    auto along = distance - leg.distance;

    auto easing = Easing {leg};
    easing.easeTowards(legBefore(road, index), along);
    easing.easeTowards(legAfter(road, index), leg.length - along);

    // The road that it joins has the same direction for everyone.
    if (road.joinsSuccessor && index + 1 == road.legs.size())
        easing.easeTowards(poseAt({*road.successor, road.entryDistance}).direction,
                           1.0,
                           leg.length - along);

    return {{(float) (leg.start.x + leg.direction.x * along),
             (float) (leg.start.z + leg.direction.z * along)},
            easing.direction()};
}
} // namespace blendiny::Traffic
