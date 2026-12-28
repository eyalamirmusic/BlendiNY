#include "Angles.h"

#include <cmath>
#include <numbers>

namespace blendiny::World
{
PointXZ localXAxis(float yaw)
{
    return {std::cos(yaw), -std::sin(yaw)};
}

PointXZ localZAxis(float yaw)
{
    return {std::sin(yaw), std::cos(yaw)};
}

float yawFromBearing(float bearing)
{
    return std::numbers::pi_v<float> - bearing;
}
} // namespace blendiny::World
