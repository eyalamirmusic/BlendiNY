#pragma once

#include "GroundScans.h"

namespace blendiny::Render
{
// The nearest place where the road may have been dug up and filled again.
struct RoadCut
{
    // `grain` and `chips` are those of GroundNoiseTaps, and fray the edge.
    RoadCut(const eacp::GPU::Texture2D& noise,
            const ScannedPlace& place,
            const eacp::GPU::Float4& grain,
            const eacp::GPU::Float4& chips);

    // The CutCell it lies in.
    eacp::GPU::Float2 cell;

    // Random numbers of this cut.
    eacp::GPU::Float4 seed;

    // Metres from the middle of the cut, along the grid.
    eacp::GPU::Float2 fromMiddle;

    // 1, or 0 where there is none after all.
    eacp::GPU::Float isOpen;

    // Metres to the edge, negative inside.
    eacp::GPU::Float distance;

    // Along the grid, away from the cut.
    eacp::GPU::Float2 outwards;

    // Half as wide as a pixel, across the edge.
    eacp::GPU::Float pixel;

    // From 0 to 1: the new asphalt, and the sealed joint around it.
    eacp::GPU::Float fill;
    eacp::GPU::Float rim;
};
} // namespace blendiny::Render
