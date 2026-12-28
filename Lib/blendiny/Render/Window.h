#pragma once

#include "Facade.h"

namespace blendiny::Render
{
// What fills the openings of a building: glass set back from the wall, behind bars.
// The same all over the building. Lengths are in metres.
struct WindowDesign
{
    // From the face of the wall back to the glass.
    eacp::GPU::Float relief;

    // Between the opening and the sash, all round.
    eacp::GPU::Float gap;

    eacp::GPU::Float panesAcross;
    eacp::GPU::Float panesUp;

    // Half the width of the upright and of the level bars.
    eacp::GPU::Float uprightBar;
    eacp::GPU::Float levelBar;

    // One more level bar, at a share of the opening's height.
    eacp::GPU::Float extraBarAt;
    eacp::GPU::Float extraBar;

    // Half the width of the bar that divides a window into a narrow and a wide
    // part, or 0. Only the narrow part has level bars then.
    eacp::GPU::Float divider;

    // 0 or 1: moves the narrow part to the other side of the window.
    eacp::GPU::Float dividerSide;
};

// Shares of the pixel, 0 to 1. The rest of it is wall.
struct WindowCoverage
{
    // The sides of the recess that the eye sees: level ones and upright ones.
    eacp::GPU::Float sill;
    eacp::GPU::Float jamb;

    eacp::GPU::Float frame;
    eacp::GPU::Float glass;

    eacp::GPU::Float whole() const { return sill + jamb + frame + glass; }

    // Of the pixel's width that is between the sides of an opening, and of its
    // height that is between sill and head.
    eacp::GPU::Float acrossOpening;
    eacp::GPU::Float upOpening;
};

// Of either stage.
WindowDesign windowDesignOf(const BuildingFields& building,
                            const FacadeOpening& opening);

// Of windows like the one in the pixel's own bay. Of the fragment stage only.
// `slope` is how far the eye is along the wall and up it, for each metre in front of
// it. Every share averages to the true one at any distance.
WindowCoverage windowCoverage(const FacadeLayout& layout,
                              const FacadeOpening& opening,
                              const WindowDesign& design,
                              const FacadePlace& place,
                              const eacp::GPU::Float2& slope);
} // namespace blendiny::Render
