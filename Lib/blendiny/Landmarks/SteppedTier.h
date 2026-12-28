#pragma once

#include "Landmark.h"

#include <string_view>

namespace blendiny::Landmarks
{
// Reaches out from the end of the block before it, on both sides of the centre.
struct Block
{
    float halfWidth = 0.f;
    float halfDepth = 0.f;

    // One digit per strip of windows, outwards from the centre.
    std::string_view strips;
};

// A tier that is the same on both sides of both its axes, with its outline and
// faces set. The first block is the centre one, the widest the last. The faces run
// from the south one's west end round by east and north; the west end is last.
Tier steppedTier(World::PointXZ centre,
                 const eacp::Vector<Block>& blocks,
                 std::string_view endStrips);
} // namespace blendiny::Landmarks
