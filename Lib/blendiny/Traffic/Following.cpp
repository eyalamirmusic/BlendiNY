#include "Following.h"

#include "Merges.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto leaderStandingGap = 1.84;
constexpr auto leaderSearchDistance = 34.0;
constexpr auto leaderSearchSuccessors = 7;
constexpr auto samePlaceDistance = 0.001;

// How far from a fork a vehicle still has part of its body in the other way.
constexpr auto metresBesideAfterFork = 13.0;

constexpr auto brakingBehindLeader = 2.5;
constexpr auto corneringSpeed = 4.9;
constexpr auto brakingBeforeCorner = 2.6;
constexpr auto cornerSearchDistance = 24.0;
constexpr auto cornerSearchSuccessors = 2;

constexpr auto brakingForWalker = 3.5;
constexpr auto hardestBraking = 7.3;

constexpr auto walkerSearchDistance = 23.0;
constexpr auto walkerStandingGap = 1.25;
constexpr auto walkerSideMargin = 1.08;
constexpr auto walkerHeightRange = 3.45;

constexpr auto standstillSpeed = 0.001;
constexpr auto shortestStep = 0.001;

constexpr auto brakeLampSpeed = 0.24;
constexpr auto brakeLampBraking = 0.89;
constexpr auto brakeLampHold = 0.197;
constexpr auto brakeLampRelease = 0.63;

double followingSeconds(VehicleModel model)
{
    switch (model)
    {
        case VehicleModel::Van:
            return 0.903;
        case VehicleModel::Truck:
            return 0.982;
        default:
            return 0.784;
    }
}

double accelerationOf(VehicleModel model)
{
    auto isHeavy = model == VehicleModel::Van || model == VehicleModel::Truck;
    return isHeavy ? 1.83 : 2.3;
}

double speedToSlowWithin(double metres, double braking, double finalSpeed = 0.0)
{
    auto squared = finalSpeed * finalSpeed + 2.0 * braking * metres;
    return std::sqrt(std::max(0.0, squared));
}

double halfLengths(const Vehicle& a, const Vehicle& b)
{
    return ((double) a.size().length + b.size().length) / 2.0;
}

void updateBrakeLamps(Vehicle& vehicle,
                      double speedGained,
                      double wanted,
                      double seconds)
{
    auto& remaining = vehicle.brakeLampSeconds;

    if (speedGained > brakeLampRelease * seconds)
        remaining = 0.0;
    else if (wanted < brakeLampSpeed || -speedGained > brakeLampBraking * seconds)
        remaining = brakeLampHold;
    else
        remaining = std::max(0.0, remaining - seconds);
}
} // namespace

std::optional<Leader>
    findLeader(const Fleet& fleet, const ActiveRoads& roads, VehicleIndex follower)
{
    auto& vehicle = fleet[follower];
    auto start = vehicle.place.distance;
    auto nearest = MotionPlan::unlimited;
    auto leader = std::optional<Leader> {};
    auto& graph = roads.getGraph();

    auto consider = [&](VehicleIndex index, double distance)
    {
        if (index == follower || distance <= samePlaceDistance
            || distance >= nearest)
            return;

        auto& other = fleet[index];
        nearest = distance;
        leader = Leader {distance - halfLengths(vehicle, other) - leaderStandingGap,
                         other.speed};
    };

    for (auto& ahead: roads.walk(vehicle.place.road,
                                 leaderSearchSuccessors,
                                 start + leaderSearchDistance))
    {
        auto& road = graph[ahead.road];
        auto roadStart = ahead.distance - start;

        for (auto index: fleet.onRoad(ahead.road))
            consider(index, roadStart + fleet[index].place.distance);

        if (road.startsBeside)
            for (auto index: fleet.onRoad(*road.startsBeside))
                if (fleet[index].place.distance < metresBesideAfterFork)
                    consider(index, roadStart + fleet[index].place.distance);

        for (auto merging: road.mergingRoads)
            for (auto index: fleet.onRoad(merging))
                if (fleet[index].isMerging)
                    consider(index,
                             roadStart + distanceBeside(graph, fleet[index].place));

        // Those beside it count once it may move over.
        if (road.mergeStart && !vehicle.isMerging)
            break;
    }

    return leader;
}

MotionPlan planBehind(const Vehicle& vehicle, const std::optional<Leader>& leader)
{
    auto plan = MotionPlan {};
    plan.limitSpeed(vehicle.cruisingSpeed);

    if (leader)
    {
        auto interval = leader->speed * followingSeconds(vehicle.kind.model);
        plan.limitRoom(leader->gap);
        plan.limitSpeed(speedToSlowWithin(
            leader->gap - interval, brakingBehindLeader, leader->speed));
    }

    return plan;
}

void limitForCorner(MotionPlan& plan,
                    const Vehicle& vehicle,
                    const ActiveRoads& roads)
{
    auto [road, distance] = vehicle.place;

    for (auto& ahead:
         roads.walk(road, cornerSearchSuccessors, distance + cornerSearchDistance))
    {
        if (auto corner = roads.getGraph()[ahead.road].cornerStart)
        {
            auto metres = std::max(0.0, ahead.distance + *corner - distance);
            plan.limitSpeed(
                speedToSlowWithin(metres, brakingBeforeCorner, corneringSpeed));
        }
    }
}

void limitForWalker(MotionPlan& plan,
                    const Vehicle& vehicle,
                    const RoadPose& pose,
                    float roadHeight,
                    const Viewer& viewer)
{
    if (!viewer.isOnFoot)
        return;

    auto size = vehicle.size();
    auto x = (double) viewer.position.x - pose.position.x;
    auto z = (double) viewer.position.z - pose.position.z;
    auto ahead = x * pose.direction.x + z * pose.direction.z;
    auto aside = std::abs(z * pose.direction.x - x * pose.direction.z);
    auto height = std::abs((double) viewer.eyeHeight - roadHeight);

    if (ahead <= 0.0 || ahead >= walkerSearchDistance
        || aside >= size.width / 2.0 + walkerSideMargin
        || height >= walkerHeightRange)
        return;

    stopBeforeWalker(plan, ahead - size.length / 2.0 - walkerStandingGap);
}

void stopBeforeWalker(MotionPlan& plan, double room)
{
    plan.limitRoom(room);
    plan.limitSpeed(speedToSlowWithin(room, brakingForWalker));
}

void drive(Vehicle& vehicle,
           const MotionPlan& plan,
           const ActiveRoads& roads,
           double seconds)
{
    auto previous = vehicle.speed;
    auto fastest = std::max(0.0, plan.room / std::max(shortestStep, seconds));
    auto wanted = std::clamp(plan.speed, 0.0, fastest);

    auto isNew = vehicle.metresTravelled == 0.0;
    auto initial = isNew ? std::min(previous, wanted) : previous;
    auto accelerated = initial + accelerationOf(vehicle.kind.model) * seconds;
    auto braked = std::max(wanted, initial - hardestBraking * seconds);
    vehicle.speed =
        wanted < standstillSpeed ? 0.0 : std::min({fastest, accelerated, braked});

    updateBrakeLamps(vehicle, vehicle.speed - previous, wanted, seconds);

    auto metres = vehicle.speed * seconds;
    vehicle.metresTravelled += metres;

    auto roadBefore = vehicle.place.road;
    vehicle.place = roads.advance(vehicle.place, metres);

    if (vehicle.place.road != roadBefore)
        vehicle.place.road =
            roads.getGraph().wayOf(vehicle.number, vehicle.place.road);
}
} // namespace blendiny::Traffic
