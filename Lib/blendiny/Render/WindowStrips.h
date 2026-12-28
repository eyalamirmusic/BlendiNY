#pragma once

#include "Cornice.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// The one vertical strip of windows at the middle of a wall, between blank stone.
// Lengths are in metres.
struct WindowStrip
{
    // Where the pixel's window is, for paneRandom().
    FacadeLayout paneLayout(const FacadeLayout& layout) const;
    FacadePlace panePlace(const FacadePlace& place) const;

    // False on a wall whose windows are spread evenly.
    eacp::GPU::Bool isDrawn;

    eacp::GPU::Float width;
    eacp::GPU::Float windowWidth;

    // From the wall's first point.
    eacp::GPU::Float start;

    // A StripStyle.
    eacp::GPU::UInt style;
};

// Shares of the pixel. All are 0 on a wall without a strip.
struct StripCoverage
{
    eacp::GPU::Float stone() const
    {
        return whole - glass - frame - bars - spandrel;
    }

    // The storeys that have the strip, with the stone beside it.
    eacp::GPU::Float whole;

    eacp::GPU::Float glass;
    eacp::GPU::Float frame;

    // The bright uprights at the sides of every window.
    eacp::GPU::Float bars;

    // Between the windows of two storeys.
    eacp::GPU::Float spandrel;
};

// Linear albedo.
struct StripColours
{
    eacp::GPU::Float3 frame;
    eacp::GPU::Float3 bars;
    eacp::GPU::Float3 spandrel;
};

// Of either stage.
WindowStrip windowStripOf(const WallFields& wall,
                          const BuildingFields& building,
                          const FacadeLayout& layout);
StripColours stripColoursOf(EACPModels::Blocks::ComposedProgram& program,
                            const WindowStrip& strip);

// Of the fragment stage only.
StripCoverage stripCoverage(EACPModels::Blocks::ComposedProgram& program,
                            const WindowStrip& strip,
                            const FacadeLayout& layout,
                            const GroundShares& ground,
                            const FacadePlace& place);

// Puts the strip's glass and stone in place of what the wall has there. Its other
// parts have colours of their own and stay in `strip`.
void replaceWithStrip(const StripCoverage& strip,
                      WindowCoverage& windows,
                      TrimCoverage& trim,
                      CorniceCoverage& cornice);
} // namespace blendiny::Render
