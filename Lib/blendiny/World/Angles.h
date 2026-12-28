#pragma once

#include "Points.h"

#include <numbers>

namespace blendiny::World
{
inline constexpr auto halfTurn = std::numbers::pi_v<float>;
inline constexpr auto quarterTurn = halfTurn / 2.f;

// Every angle in World is a yaw in radians, turning as three.js's makeRotationY
// does. At zero an object's own x and z axes are the world's.
PointXZ localXAxis(float yaw);
PointXZ localZAxis(float yaw);

// From Blendi's other convention, clockwise from uptown (-z). The local z axis
// points along the bearing, and the local x axis to its left.
float yawFromBearing(float bearing);
} // namespace blendiny::World
