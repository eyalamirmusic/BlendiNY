#pragma once

#include "Window.h"

namespace blendiny::Render
{
// What stands in one bay of one storey.
struct BayDesign
{
    FacadeOpening opening;
    WindowDesign window;
};

// Shop fronts, or the windows of homes, with one entrance to the building. In a
// civic building every bay is an entrance.
struct GroundStorey
{
    // Counted from 0 on this wall.
    eacp::GPU::Float entranceColumn;

    // 1 when the usual bay holds a front, as an entrance does: a shop's or a
    // garage's. 0 when it holds a home's window.
    eacp::GPU::Float usualIsFront;

    // 0 or 1.
    eacp::GPU::Float usualIsEntrance;
};

// How much of a pixel the ground storey takes up, 0 to 1.
struct GroundShares
{
    eacp::GPU::Float fronts() const { return storey * front; }
    eacp::GPU::Float homes() const { return storey - fronts(); }

    // Of the pixel.
    eacp::GPU::Float storey;

    // Of the bays in the pixel.
    eacp::GPU::Float front;

    // How far the pixel's window is one of the ground storey, of a front, and of an
    // entrance. 0 or 1 until the pixel outgrows a storey or a bay; then their shares.
    eacp::GPU::Float drawnStorey;
    eacp::GPU::Float drawnFront;
    eacp::GPU::Float drawnEntrance;
};

// Of either stage.
GroundStorey groundStoreyOf(const BuildingFields& building,
                            const FacadeLayout& layout);

// Of the fragment stage only.
GroundShares groundSharesOf(const FacadeLayout& layout,
                            const FacadeOpening& upperOpening,
                            const GroundStorey& ground,
                            const FacadePlace& place);

// What to draw in the pixel's bay, given what an upper storey has there.
BayDesign bayDesignOf(const BuildingFields& building,
                      const FacadeLayout& layout,
                      const BayDesign& upper,
                      const GroundShares& shares);

// How much of the wall's colour is trim.
eacp::GPU::Float groundTrimShare(const BuildingFields& building,
                                 const GroundShares& shares);

// How much the glass of a front reflects, seen straight on.
eacp::GPU::Float frontReflectance(const BuildingFields& building);
} // namespace blendiny::Render
