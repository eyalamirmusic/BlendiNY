#pragma once

#include <blendiny/World/Points.h>

namespace blendiny::Traffic
{
// Whoever the traffic appears around.
struct Viewer
{
    World::PointXZ position;

    // World height, in metres.
    float eyeHeight = 0.f;

    // Cars stop for someone on foot.
    bool isOnFoot = false;
};
} // namespace blendiny::Traffic
