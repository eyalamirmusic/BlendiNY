#pragma once

#include "PlanVector.h"

#include <cmath>

namespace blendiny::Movement
{
// The directions a yaw faces and has on its right, both of unit length.
struct PlanAxes
{
    explicit PlanAxes(double yaw)
        : forward {std::sin(yaw), -std::cos(yaw)}
        , right {std::cos(yaw), std::sin(yaw)}
    {
    }

    double alongOf(PlanVector vector) const
    {
        return vector.x * forward.x + vector.z * forward.z;
    }

    double acrossOf(PlanVector vector) const
    {
        return vector.x * right.x + vector.z * right.z;
    }

    PlanVector forward;
    PlanVector right;
};
} // namespace blendiny::Movement
