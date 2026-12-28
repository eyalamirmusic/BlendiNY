#include "VehicleAppearance.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Traffic
{
namespace
{
constexpr auto roadBelowTerrain = 0.145f;
constexpr auto pitchReach = 1.7f;
constexpr auto steepestPitch = 0.18f;

float wheelTurnOf(const Vehicle& vehicle)
{
    auto turn = vehicle.metresTravelled / vehicle.size().wheelRadius;
    return (float) std::fmod(turn, 2.0 * std::numbers::pi);
}

// Follows the bend of the road below the vehicle.
float steeringOf(const Vehicle& vehicle, const RoadGraph& graph)
{
    constexpr auto wheelbasePerLength = 0.6;
    constexpr auto shortestSpan = 0.5;
    constexpr auto mostSteering = 0.6;

    auto& place = vehicle.place;
    auto wheelbase = wheelbasePerLength * vehicle.size().length;
    auto behind = std::max(place.distance - wheelbase / 2.0, 0.0);
    auto ahead =
        std::min(place.distance + wheelbase / 2.0, graph[place.road].length);

    if (ahead - behind < shortestSpan)
        return 0.f;

    auto from = graph.poseAt({place.road, behind}).direction;
    auto to = graph.poseAt({place.road, ahead}).direction;
    auto turnToTheLeft =
        std::atan2(from.z * to.x - from.x * to.z, from.x * to.x + from.z * to.z);
    auto steering = std::atan(wheelbase * turnToTheLeft / (ahead - behind));

    return (float) std::clamp(steering, -mostSteering, mostSteering);
}
} // namespace

RoadSlope roadSlopeAt(const World::Terrain& terrain, RoadPose pose)
{
    auto heightAhead = [&](float metres)
    {
        return terrain.heightAt({pose.position.x + pose.direction.x * metres,
                                 pose.position.z + pose.direction.z * metres});
    };

    auto rise = heightAhead(pitchReach) - heightAhead(-pitchReach);

    return {.height = heightAhead(0.f) - roadBelowTerrain,
            .pitch = std::clamp(
                rise / (2.f * pitchReach), -steepestPitch, steepestPitch)};
}

VehicleAppearance appearanceOf(const Vehicle& vehicle,
                               const RoadGraph& graph,
                               const World::Terrain& terrain)
{
    auto pose = graph.poseAt(vehicle.place);
    auto slope = roadSlopeAt(terrain, pose);

    return {.kind = vehicle.kind,
            .position = pose.position,
            .height = slope.height,
            .forward = pose.direction,
            .pitch = slope.pitch,
            .wheelTurn = wheelTurnOf(vehicle),
            .steering = steeringOf(vehicle, graph),
            .isBraking = vehicle.isBraking()};
}
} // namespace blendiny::Traffic
