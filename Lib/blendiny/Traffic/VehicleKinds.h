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
} // namespace blendiny::Traffic
