#pragma once

#include <blendiny/World/Points.h>

#include <cstdint>

namespace blendiny::Pedestrians
{
// Everything needed to draw one person.
struct PedestrianAppearance
{
    // Alone decides the body, the clothes and their colours.
    std::uint32_t id = 0;

    // On the ground, below the middle of the body.
    World::PointXZ position;
    float height = 0.f;

    // Radians, as World's yaw: the person faces World::localZAxis(heading). May
    // exceed a full turn.
    float heading = 0.f;

    // The part of the walk cycle of two steps that is done, from 0 to below 1.
    float gait = 0.f;

    // Metres per second.
    float pace = 0.f;

    float opacity = 1.f;

    // As in WalkState, for those who are stopping or starting.
    float strideWeight = 1.f;

    // Stands still, for example at a crossing, whatever the stride's weight.
    bool isWaiting = false;
};
} // namespace blendiny::Pedestrians
