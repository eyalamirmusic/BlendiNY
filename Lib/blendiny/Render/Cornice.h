#pragma once

#include "Trim.h"

namespace blendiny::Render
{
// The sun as a wall sees it.
struct SunOnWall
{
    // How far up it is, for each metre in front of the wall.
    eacp::GPU::Float slope;

    // How squarely it falls on the wall, 0 to 1. 0 in shadow.
    eacp::GPU::Float facing;
};

// Shares of the pixel.
struct CorniceCoverage
{
    // Hides all that is behind it.
    eacp::GPU::Float whole;

    // Times its brightness, so it can pass `whole`.
    eacp::GPU::Float trim;

    // How much its shadow darkens the wall below it.
    eacp::GPU::Float shade;
};

// Of the fragment stage only. `opening` is that of the upper storeys.
CorniceCoverage corniceCoverage(const BuildingFields& building,
                                const FacadeLayout& layout,
                                const FacadeOpening& opening,
                                const FacadePlace& place,
                                const SunOnWall& sun);

// How much of the sky's light the surroundings leave, 0 to 1. Of a wall with
// openings. `heightAboveSea` is in metres.
eacp::GPU::Float skyAccess(const FacadeOpening& opening,
                           const FacadePlace& place,
                           const eacp::GPU::Float& heightAboveSea);
} // namespace blendiny::Render
