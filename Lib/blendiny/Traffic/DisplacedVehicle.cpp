#include "DisplacedVehicle.h"

#include "Junctions.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
void followBody(Vehicle& vehicle,
                DisplacedVehicle& displaced,
                const ActiveRoads& roads)
{
    constexpr auto longestMove = 1.2;

    auto& body = displaced.body;
    auto lane = roads.getGraph().poseAt(vehicle.place);
    auto x = (double) body.position.x - lane.position.x;
    auto z = (double) body.position.z - lane.position.z;
    auto ahead = x * lane.direction.x + z * lane.direction.z;
    auto metres = std::max(std::clamp(ahead, -longestMove, longestMove),
                           -vehicle.place.distance);

    vehicle.place = roads.advance(vehicle.place, metres);
    vehicle.metresTravelled += metres;

    displaced.lane = roads.getGraph().poseAt(vehicle.place);
    auto& direction = displaced.lane.direction;
    vehicle.speed = std::max(0.0,
                             (double) body.velocity.x * direction.x
                                 + (double) body.velocity.z * direction.z);
}

void followBody(Vehicle& vehicle,
                DisplacedVehicle& displaced,
                const MotionPlan& plan,
                const ActiveRoads& roads,
                double seconds)
{
    constexpr auto standingSpeed = 0.14;
    constexpr auto brakeLampSeconds = 0.19;

    followBody(vehicle, displaced, roads);
    displaced.wantedSpeed = std::max(0.0, std::min(plan.speed, plan.room / seconds));

    auto isBraking =
        vehicle.speed < standingSpeed || displaced.wantedSpeed < vehicle.speed;
    vehicle.brakeLampSeconds =
        isBraking ? brakeLampSeconds
                  : std::max(0.0, vehicle.brakeLampSeconds - seconds);
}

void showBody(VehicleAppearance& appearance,
              const DisplacedVehicle& displaced,
              const World::Terrain& terrain)
{
    auto pose = RoadPose {displaced.body.position, displaced.body.forward};
    auto slope = roadSlopeAt(terrain, pose);

    appearance.position = pose.position;
    appearance.forward = pose.direction;
    appearance.height = slope.height;
    appearance.pitch = slope.pitch;
    appearance.steering = 0.f;
}

bool isInsideJunction(const Vehicle& vehicle, const RoadGraph& graph)
{
    auto& road = graph[vehicle.place.road];
    auto halfLength = vehicle.size().length / 2.0;
    auto front = vehicle.place.distance + halfLength;
    auto rear = vehicle.place.distance - halfLength;

    auto isBeforeEndOfJunction = [&](RoadIndex before)
    { return graph[before].node && rear < graph[before].clearDistance; };

    return (road.node
            && front > road.length - road.stopDistance + Junctions::lineTolerance)
           || std::ranges::any_of(road.predecessors, isBeforeEndOfJunction);
}

bool isBetweenLanes(const Vehicle& vehicle, const RoadGraph& graph)
{
    auto start = graph[vehicle.place.road].mergeStart;
    return start && !vehicle.isMerging && vehicle.place.distance > *start;
}

bool isWithinSightOf(const RoadPose& pose, const PlayerCar& body)
{
    constexpr auto sight = 54.0;
    auto& position = body.position;

    return std::abs((double) position.x - pose.position.x) < sight
           && std::abs((double) position.z - pose.position.z) < sight;
}
} // namespace blendiny::Traffic
