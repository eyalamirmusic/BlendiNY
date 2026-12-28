#pragma once

#include "Vehicle.h"

#include <blendiny/World/Terrain.h>

namespace blendiny::Traffic
{
// Everything needed to draw one vehicle, moving or parked.
struct VehicleAppearance
{
    VehicleKind kind;

    // Below the middle of the vehicle, where the tyres touch the road.
    World::PointXZ position;
    float height = 0.f;

    // Of length 1, level, towards the vehicle's front.
    World::PointXZ forward {0.f, -1.f};

    // Radians, positive when the front is higher.
    float pitch = 0.f;

    // Radians the wheels have rolled forwards, below a full turn.
    float wheelTurn = 0.f;

    // Radians the front wheels are turned, positive to the left.
    float steering = 0.f;

    // Radians, positive when the right side is higher.
    float roll = 0.f;

    bool isBraking = false;

    // The side whose lamps are lit at this moment.
    Turn indicator = Turn::None;
};

struct RoadSlope
{
    float height = 0.f;

    // As in VehicleAppearance.
    float pitch = 0.f;
};

RoadSlope roadSlopeAt(const World::Terrain& terrain, RoadPose pose);

// Never indicates yet.
VehicleAppearance appearanceOf(const Vehicle& vehicle,
                               const RoadGraph& graph,
                               const World::Terrain& terrain);
} // namespace blendiny::Traffic
