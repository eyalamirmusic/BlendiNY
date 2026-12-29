#pragma once

#include "GroundNoiseTaps.h"

namespace blendiny::Render
{
// Straight lines between slabs, along the street grid's x and its y. All in metres.
struct SlabJoints
{
    // `distances` to the nearest line of each direction, and `pixels` as
    // groundLineAt() has them, for each direction.
    SlabJoints(const eacp::GPU::Float2& distances, const eacp::GPU::Float2& pixels);

    // From 0 to 1.
    eacp::GPU::Float darkness(float halfWidth) const;

    eacp::GPU::Float2 toJoint;
    eacp::GPU::Float2 pixels;
};
} // namespace blendiny::Render
