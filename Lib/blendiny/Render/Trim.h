#pragma once

#include "GroundStorey.h"

namespace blendiny::Render
{
// The dressed stone and metal around the openings. Strengths go from 0, which leaves
// the wall as it is, to 1. Lengths are in metres.
struct TrimDesign
{
    // On each side of the line between two bays.
    eacp::GPU::Float pierWidth;

    // From the foot of the storey.
    eacp::GPU::Float beltHeight;

    // Of the piers and of the belt at the foot of each storey.
    eacp::GPU::Float order;

    eacp::GPU::Float surroundWidth;
    eacp::GPU::Float surround;
    eacp::GPU::Float lintel;
    eacp::GPU::Float ledge;

    eacp::GPU::Float keystone;
    eacp::GPU::Float keystoneBrightness;

    // From where the head of the opening starts to curve up to its crown, or 0 for a
    // square one.
    eacp::GPU::Float archRise;

    // Of the metal above and below the windows.
    eacp::GPU::Float metal;
};

// Shares of the pixel. The rest of it is window.
struct TrimCoverage
{
    // The wall in its own colour.
    eacp::GPU::Float backing;

    eacp::GPU::Float metal;

    // Times its brightness, so it can pass 1.
    eacp::GPU::Float trim;
};

// False for the types whose windows are set flush in glass, metal or plain walls.
eacp::GPU::Bool hasDressedOpenings(const BuildingFields& building);

// The rest is of the fragment stage only. `opening` is the one in the pixel's own
// bay.
TrimDesign trimDesignOf(const BuildingFields& building,
                        const FacadeLayout& layout,
                        const FacadeOpening& opening,
                        const GroundShares& ground,
                        const FacadePlace& place);

// The share of the pixel in the corners that an arch cuts from the opening.
eacp::GPU::Float archCorners(const FacadeLayout& layout,
                             const FacadeOpening& opening,
                             const TrimDesign& design,
                             const FacadePlace& place);

// The wall hides what is behind the corners of an arch.
WindowCoverage behindArch(const WindowCoverage& windows,
                          const eacp::GPU::Float& corners);

// `windows` as behindArch() gives them.
TrimCoverage trimCoverage(const FacadeLayout& layout,
                          const FacadeOpening& opening,
                          const TrimDesign& design,
                          const eacp::GPU::Float& corners,
                          const WindowCoverage& windows,
                          const FacadePlace& place);
} // namespace blendiny::Render
