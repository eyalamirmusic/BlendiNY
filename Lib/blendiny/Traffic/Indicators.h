#pragma once

#include "ActiveRoads.h"
#include "Vehicle.h"

namespace blendiny::Traffic
{
// The side whose lamps are lit at this moment, on the way to a turn. Each vehicle
// blinks in its own rhythm.
Turn litIndicatorOf(const Vehicle& vehicle,
                    const ActiveRoads& roads,
                    double seconds);
} // namespace blendiny::Traffic
