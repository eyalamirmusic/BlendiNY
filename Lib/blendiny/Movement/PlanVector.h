#pragma once

#include <blendiny/World/Points.h>

namespace blendiny::Movement
{
// Metres on the ground plane, in doubles because a slow walker moves less in one
// frame than a float can resolve at the city's far end.
struct PlanVector
{
    World::PointXZ rounded() const { return {(float) x, (float) z}; }

    double x = 0.0;
    double z = 0.0;
};
} // namespace blendiny::Movement
