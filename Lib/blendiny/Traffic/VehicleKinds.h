#pragma once

#include "LaneRandom.h"
#include "VehicleKind.h"

#include <blendiny/World/Points.h>

namespace blendiny::Traffic
{
// Which vehicles are likely. All but Parked are for moving ones.
enum class VehicleMix
{
    Busy,
    Local,
    Passing,
    Parked
};

// `position` is where the vehicle appears: some taxis uptown are green.
VehicleKind
    drawVehicleKind(LaneRandom& random, VehicleMix mix, World::PointXZ position);

struct VehicleDraw
{
    VehicleKind kind;

    // Radians. Also decides a parked vehicle's finishing touches.
    double spin = 0.0;
};

// The same kind as drawVehicleKind() would draw.
VehicleDraw drawVehicle(LaneRandom& random, VehicleMix mix, World::PointXZ position);

// One of the bodies that privately owned cars of the model have.
VehicleShell privateShell(VehicleModel model, double spin);

// A van or a truck to park where one always loads. Uses up as many random numbers as
// drawVehicleKind() would for a parked vehicle.
VehicleKind drawDeliveryKind(LaneRandom& random, VehicleShell shell);
} // namespace blendiny::Traffic
