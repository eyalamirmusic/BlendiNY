#pragma once

#include "Bridge.h"

namespace blendiny::Bridges
{
// Two cables on each side, from anchorage to anchorage over both towers.
struct CablePlan
{
    // From the axis.
    float innerOffset = 0.f;
    float outerOffset = 0.f;

    float diameter = 0.f;
    SrgbColour colour;

    // The middle of the cables, above sea level.
    float heightAtTowers = 0.f;
    float heightAtMidspan = 0.f;
    float heightAtAnchorages = 0.f;

    // Below the straight line, halfway between a tower and an anchorage.
    float sideSag = 0.f;

    // Straight stretches, with a hanger between every two of them.
    int mainBays = 0;
    int sideBays = 0;
    bool sideSpansHang = false;

    // The feet of the hangers, above the upper road, or the only one. They stand on
    // brackets that stick out of what they carry from this offset on.
    float hangerRise = 0.f;
    float bracketStart = 0.f;
};

// The bridge has to be cut into pieces already.
void addCables(Bridge& bridge, const CablePlan& plan);
} // namespace blendiny::Bridges
