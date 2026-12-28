#include "RoadLegs.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto shortestLeg = 0.02;

// Some lanes end in a short leg that only goes on straight, and the corner starts
// before it.
constexpr auto longestStraightTail = 4.1;
constexpr auto straightTailTolerance = 0.016;

constexpr auto shortestStartOfCorner = 2.0;

// From where a turned road joins the next to where the junction ends.
constexpr auto clearDistanceAfterCorner = 3.1;

double straightLineBetween(World::PointXZ a, World::PointXZ b)
{
    return std::hypot((double) b.x - a.x, (double) b.z - a.z);
}

bool isOnLeg(const Leg& leg, World::PointXZ point)
{
    auto x = (double) point.x - leg.start.x;
    auto z = (double) point.z - leg.start.z;

    return std::abs(x * leg.direction.z - z * leg.direction.x)
               < straightTailTolerance
           && x * leg.direction.x + z * leg.direction.z < leg.length;
}

// The leg that the corner cuts.
int lastStraightLeg(const Road& road, World::PointXZ cornerStart)
{
    auto last = road.legs.size() - 1;
    auto hasTail = last > 0 && road.legs[last].length < longestStraightTail;

    return hasTail && isOnLeg(road.legs[last - 1], cornerStart) ? last - 1 : last;
}
} // namespace

void addLeg(Road& road, World::PointXZ start, World::PointXZ end)
{
    auto dx = (double) end.x - start.x;
    auto dz = (double) end.z - start.z;
    auto length = std::hypot(dx, dz);

    road.legs.add({.start = start,
                   .direction = {(float) (dx / length), (float) (dz / length)},
                   .length = length,
                   .distance = road.length});
    road.length += length;
}

void addLegs(Road& road, const eacp::Vector<World::PointXZ>& path)
{
    auto start = path.front();

    for (auto point: path)
    {
        if (straightLineBetween(start, point) > shortestLeg)
            addLeg(road, start, point);

        start = point;
    }
}

Road roadFrom(const DrivenLane& driven)
{
    auto& lane = driven.lane;
    auto road = Road {};
    road.id = lane.id;
    road.stream = driven.mainLane;
    road.tile = driven.tile;
    road.speed = lane.speed;
    road.axis = lane.isCrosstown ? StreetAxis::Crosstown : StreetAxis::Uptown;
    road.node = lane.node;
    road.hasSignal = lane.hasSignal;
    road.stopDistance = lane.stopDistance;

    // The junction's far half is taken to be as deep as the near one.
    road.clearDistance = lane.stopDistance;
    road.stalls = lane.stalls;
    addLegs(road, lane.path);
    road.laneEnd = lane.path.back();

    if (!road.legs.empty())
        road.laneEndDirection = road.legs.back().direction;

    return road;
}

bool turnAtCorner(Road& road, const World::LaneCorner& corner)
{
    auto last = lastStraightLeg(road, corner.path.front());
    auto metresToCorner =
        straightLineBetween(road.legs[last].start, corner.path.front());

    if (metresToCorner < shortestStartOfCorner
        || metresToCorner > road.legs[last].length)
        return false;

    auto line = road.length - road.stopDistance;

    while (road.legs.size() > last + 1)
        road.legs.pop_back();

    road.legs[last].length = metresToCorner;
    road.length = road.legs[last].distance + metresToCorner;
    road.cornerStart = road.length;
    addLegs(road, corner.path);

    road.stopDistance = road.length - line;
    road.clearDistance = clearDistanceAfterCorner;
    road.turn = corner.side == World::TurnSide::Left ? Turn::Left : Turn::Right;
    return true;
}

namespace
{
constexpr auto shortestMergingRoad = 52.0;
constexpr auto fastestMergingRoad = 12.0;
constexpr auto widestMove = 3.48;
constexpr auto mostLengthDifference = 0.8;
constexpr auto leastCosineBeside = 0.9996;

constexpr auto metresFromMergeToLine = 7.0;
constexpr auto earliestMergeStart = 15.0;
constexpr auto longestMove = 30.0;
constexpr auto shortestMove = 24.0;
constexpr auto mergeLegLength = 1.5;

struct MergeSpan
{
    double start = 0.0;
    double end = 0.0;
};

MergeSpan mergeSpanOf(const Road& road, const Road& target)
{
    auto length = straightLineBetween(road.legs.front().start, road.laneEnd);
    auto end = std::min(length, target.length)
               - std::max(road.stopDistance, target.stopDistance)
               - metresFromMergeToLine;
    return {std::max(earliestMergeStart, end - longestMove), end};
}

World::PointXZ pointOn(const Leg& leg, double distance)
{
    return {(float) (leg.start.x + leg.direction.x * distance),
            (float) (leg.start.z + leg.direction.z * distance)};
}

// From 0 to 1, without sideways speed or acceleration at either end.
double easedShare(double share)
{
    return share * share * share * (10.0 + share * (-15.0 + 6.0 * share));
}
} // namespace

bool canMoveOver(const Road& road, const Road& target)
{
    if (road.legs.size() != 1 || target.legs.size() != 1
        || road.length < shortestMergingRoad || road.speed > fastestMergingRoad)
        return false;

    auto& leg = road.legs.front();
    auto& other = target.legs.front();
    auto cosine = (double) leg.direction.x * other.direction.x
                  + (double) leg.direction.z * other.direction.z;
    auto [start, end] = mergeSpanOf(road, target);

    return cosine >= leastCosineBeside
           && std::abs(road.length - target.length) <= mostLengthDifference
           && straightLineBetween(leg.start, other.start) <= widestMove
           && straightLineBetween(road.laneEnd, target.laneEnd) <= widestMove
           && end - start >= shortestMove;
}

void moveOver(Road& road, const Road& target)
{
    auto own = road.legs.front();
    auto& other = target.legs.front();
    auto [start, end] = mergeSpanOf(road, target);
    auto aheadOfOther = ((double) own.start.x - other.start.x) * other.direction.x
                        + ((double) own.start.z - other.start.z) * other.direction.z;

    auto pointAt = [&](double share)
    {
        auto distance = std::lerp(start, end, share);
        auto from = pointOn(own, distance);
        auto to = pointOn(other, distance + aheadOfOther);
        auto moved = easedShare(share);
        return World::PointXZ {(float) std::lerp((double) from.x, to.x, moved),
                               (float) std::lerp((double) from.z, to.z, moved)};
    };

    auto path = eacp::Vector<World::PointXZ> {own.start};
    auto numLegs = (int) std::ceil((end - start) / mergeLegLength);

    for (auto leg = 0; leg <= numLegs; ++leg)
        path.add(pointAt((double) leg / numLegs));

    road.legs.clear();
    road.length = 0.0;
    addLegs(road, path);

    auto toOther =
        World::PointXZ {other.start.x - own.start.x, other.start.z - own.start.z};
    auto side =
        (double) own.direction.x * toOther.z - (double) own.direction.z * toOther.x;

    road.turn = side > 0.0 ? Turn::Right : Turn::Left;
    road.mergeStart = start;
    road.entryDistance = end + aheadOfOther;
    road.node = {};
    road.hasSignal = false;
    road.stopDistance = 0.0;
    road.clearDistance = 0.0;
}
} // namespace blendiny::Traffic
