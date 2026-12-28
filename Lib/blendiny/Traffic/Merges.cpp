#include "Merges.h"

#include "Following.h"
#include "VehicleAppearance.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto metresToAsk = 14.0;
constexpr auto metresToGo = 5.0;

constexpr auto gapToMoveOver = 2.06;
constexpr auto closingSeconds = 0.92;
constexpr auto closingSecondsBehindPlayer = 1.38;

// A standing queue leaves at least this much of the way free.
constexpr auto queueSpeed = 0.4;
constexpr auto spaceBehindQueue = 5.0;

constexpr auto gapToLeave = 2.66;
constexpr auto brakingBeforeMerge = 5.7;
constexpr auto brakingToLetIn = 8.0;

// Whoever stands this long before reaching the place has another reason to.
constexpr auto secondsToGiveUp = 2.0;

constexpr auto sideMargin = 0.28;
constexpr auto bystanderHeightRange = 2.55;
constexpr auto personWidth = 1.6;
constexpr auto personHeight = 1.7;

double metresBetweenTouching(const Vehicle& a, const Vehicle& b)
{
    return ((double) a.size().length + b.size().length) / 2.0;
}

double metresAlong(World::PointXZ a, World::PointXZ b)
{
    return (double) a.x * b.x + (double) a.z * b.z;
}

double metresAside(World::PointXZ a, World::PointXZ b)
{
    return (double) a.x * b.z - (double) a.z * b.x;
}

double speedToStopWithin(double metres)
{
    return std::sqrt(brakingBeforeMerge * std::max(0.0, metres));
}
} // namespace

double distanceBeside(const RoadGraph& graph, const RoadPlace& place)
{
    return place.distance - graph[place.road].metresToSuccessor();
}

Merges::Merges(const ActiveRoads& roadsToUse, const World::Terrain& terrainToUse)
    : roads(roadsToUse)
    , graph(roadsToUse.getGraph())
    , terrain(terrainToUse)
{
}

void Merges::beginStep(Fleet& fleet,
                       double stepSeconds,
                       std::span<const Bystander> bystanders)
{
    requests.clear();

    for (auto index = 0; index < fleet.size(); ++index)
        ask(fleet, index, stepSeconds, bystanders);

    requests.eraseIf(
        [&](const Request& request)
        {
            auto& vehicle = fleet[request.vehicle];
            auto start = *graph[vehicle.place.road].mergeStart;
            vehicle.isMerging = vehicle.place.distance >= start - metresToGo
                                && hasGap(fleet, request);
            return vehicle.isMerging;
        });
}

void Merges::ask(Fleet& fleet,
                 VehicleIndex index,
                 double stepSeconds,
                 std::span<const Bystander> bystanders)
{
    auto& vehicle = fleet[index];
    auto& road = graph[vehicle.place.road];

    if (!road.mergeStart || !roads.successor(vehicle.place.road))
    {
        vehicle.isMerging = false;
        vehicle.secondsAskingToMerge = 0.0;
        return;
    }

    auto metres = *road.mergeStart - vehicle.place.distance;

    if (vehicle.isMerging || metres > metresToAsk)
        return;

    vehicle.secondsAskingToMerge += stepSeconds;

    auto isHeldUp = metres > metresToGo && vehicle.secondsStanding > secondsToGiveUp;
    auto isInTheWay = [&](const Bystander& other)
    { return other.number != vehicle.number && isBlocked(vehicle, other); };

    if (!isHeldUp && std::ranges::none_of(bystanders, isInTheWay))
        add(fleet, {*road.successor, index});
}

void Merges::add(const Fleet& fleet, Request request)
{
    auto found = std::ranges::find(requests, request.target, &Request::target);

    if (found == requests.end())
        requests.add(request);
    else if (fleet[request.vehicle].secondsAskingToMerge
             > fleet[found->vehicle].secondsAskingToMerge)
        *found = request;
}

bool Merges::hasGap(const Fleet& fleet, const Request& request) const
{
    auto& vehicle = fleet[request.vehicle];
    auto& target = graph[request.target];
    auto own = distanceBeside(graph, vehicle.place);
    auto start = distanceBeside(
        graph, {vehicle.place.road, *graph[vehicle.place.road].mergeStart});

    auto isInTheWay = [&](const Vehicle& other, double place)
    {
        auto isAhead = place >= own;
        auto closing =
            isAhead ? vehicle.speed - other.speed : other.speed - vehicle.speed;
        auto needed = metresBetweenTouching(vehicle, other) + gapToMoveOver
                      + std::max(0.0, closing) * closingSeconds;
        auto isQueue = isAhead && other.speed < queueSpeed
                       && place < start + needed + spaceBehindQueue;

        return std::abs(place - own) < needed || isQueue;
    };

    for (auto index: fleet.onRoad(request.target))
        if (isInTheWay(fleet[index], fleet[index].place.distance))
            return false;

    for (auto before: target.predecessors)
        for (auto index: fleet.onRoad(before))
            if (isInTheWay(fleet[index],
                           fleet[index].place.distance
                               - graph[before].metresToSuccessor()))
                return false;

    for (auto merging: target.mergingRoads)
        for (auto index: fleet.onRoad(merging))
            if (index != request.vehicle && fleet[index].isMerging
                && isInTheWay(fleet[index],
                              distanceBeside(graph, fleet[index].place)))
                return false;

    return true;
}

// On the way over, or so close behind on the other lane that it would have to brake.
bool Merges::isBlocked(const Vehicle& vehicle, const Bystander& bystander) const
{
    auto& road = graph[vehicle.place.road];
    auto& body = bystander.body;
    auto size = vehicle.size();
    auto own = graph.poseAt({*road.successor, distanceBeside(graph, vehicle.place)});
    auto lane = graph.poseAt({vehicle.place.road, 0.0}).position;

    auto offset = World::PointXZ {body.position.x - own.position.x,
                                  body.position.z - own.position.z};
    auto toLane = World::PointXZ {lane.x - own.position.x, lane.z - own.position.z};
    auto ahead = metresAlong(own.direction, offset);
    auto aside = metresAside(own.direction, offset);
    auto laneAside = metresAside(own.direction, toLane);

    auto alignment = std::abs(metresAlong(own.direction, body.forward));
    auto turned = std::abs(metresAside(own.direction, body.forward));
    auto reachAlong = (body.length * alignment + body.width * turned) / 2.0;
    auto reachAside = (body.length * turned + body.width * alignment) / 2.0
                      + size.width / 2.0 + sideMargin;

    // Behind the vehicle only the other lane matters.
    auto farthestAside = ahead > 0.0 ? laneAside : 0.0;

    if (aside < std::min(0.0, farthestAside) - reachAside
        || aside > std::max(0.0, farthestAside) + reachAside)
        return false;

    auto speed = metresAlong(own.direction, body.velocity);
    auto closing = ahead > 0.0 ? vehicle.speed - speed : speed - vehicle.speed;
    auto seconds = ahead > 0.0 ? closingSeconds : closingSecondsBehindPlayer;
    auto needed = reachAlong + size.length / 2.0 + gapToMoveOver
                  + std::max(0.0, closing) * seconds;
    auto metresToEnd = road.length - vehicle.place.distance;
    auto standsOnTheWay =
        ahead > 0.0 && speed < queueSpeed && ahead < metresToEnd + needed;

    if (std::abs(ahead) >= needed && !standsOnTheWay)
        return false;

    auto height = terrain.heightAt(own.position);
    return std::abs((double) height - body.roadHeight) < bystanderHeightRange;
}

void Merges::plan(const Fleet& fleet, VehicleIndex index, MotionPlan& plan) const
{
    auto& vehicle = fleet[index];
    auto& road = graph[vehicle.place.road];

    if (road.mergeStart && !vehicle.isMerging && road.successor)
    {
        auto room = std::max(0.0, *road.mergeStart - vehicle.place.distance);
        plan.limitRoom(room);
        plan.limitSpeed(speedToStopWithin(room));
    }

    if (road.mergingRoads.empty())
        return;

    auto request = std::ranges::find(requests, vehicle.place.road, &Request::target);

    if (request == requests.end())
        return;

    auto& other = fleet[request->vehicle];
    auto from = other.place.road;
    auto room = distanceBeside(graph, {from, *graph[from].mergeStart})
                - vehicle.place.distance - metresBetweenTouching(vehicle, other)
                - gapToLeave;

    // Those already beside the other vehicle drive on.
    if (room >= -0.02
        && room + 0.2 >= vehicle.speed * vehicle.speed / brakingToLetIn)
    {
        plan.limitRoom(std::max(0.0, room));
        plan.limitSpeed(speedToStopWithin(room));
    }
}

Bystander personAt(const Viewer& viewer)
{
    return {.body = {.position = viewer.position,
                     .velocity = {},
                     .length = personWidth,
                     .width = personWidth,
                     .roadHeight = viewer.eyeHeight - (float) personHeight}};
}

void limitForWalkerWhileMerging(MotionPlan& plan,
                                const Vehicle& vehicle,
                                const ActiveRoads& roads,
                                const World::Terrain& terrain,
                                const Viewer& viewer)
{
    constexpr auto farthestLook = 24;

    for (auto metres = 0; metres < farthestLook; ++metres)
    {
        auto later = vehicle;
        later.place = roads.advance(vehicle.place, metres);

        auto pose = roads.getGraph().poseAt(later.place);
        auto offset = World::PointXZ {viewer.position.x - pose.position.x,
                                      viewer.position.z - pose.position.z};

        // Only the part of the way that leads right up to the viewer.
        if (auto ahead = metresAlong(pose.direction, offset);
            ahead <= 0.0 || ahead > 1.0)
            continue;

        auto limit = MotionPlan {};
        auto height = roadSlopeAt(terrain, pose).height;
        limitForWalker(limit, later, pose, height, viewer);

        if (limit.room == MotionPlan::unlimited)
            continue;

        stopBeforeWalker(plan, limit.room + metres);
        return;
    }
}
} // namespace blendiny::Traffic
