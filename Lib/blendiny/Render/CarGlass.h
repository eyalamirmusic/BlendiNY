#pragma once

#include <blendiny/Traffic/VehicleKind.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// How much of what is behind them the windows of cars hide, before CarGlass bends it
// to the view: those beside and before the driver, then those behind.
inline constexpr auto frontCarGlassTint = 0.385f;
float rearCarGlassTintOf(Traffic::VehicleShell shell);

// Panes whose middle is further back than this from the vehicle's middle, in metres,
// have the rear tint.
inline constexpr auto rearCarGlassStart = 0.225f;

// One pixel of a car's window, in the fragment stage.
struct CarGlassPoint
{
    // From frontCarGlassTint and rearCarGlassTintOf().
    eacp::GPU::Float tint;

    // From 0 to 1 along the pane and from its bottom to its top.
    eacp::GPU::Float2 onPane;

    // CarReflection's.
    eacp::GPU::Float glint;

    // 1 where the eye sees the side that faces the cabin, else 0.
    eacp::GPU::Float isSeenFromInside;

    // The change of the distance from the pane's edge from one pixel to the next.
    eacp::GPU::Float edgeInPixel;
};

// From 0 at the edge of a pane to about a third in its middle.
eacp::GPU::Float distanceFromPaneEdge(const eacp::GPU::Float2& onPane);

// The window with its dark printed edge, the green line inside that and the tinted
// strip at its top.
struct CarGlass
{
    explicit CarGlass(const CarGlassPoint& point);

    // 0 shows all that is behind the window, 1 nothing.
    eacp::GPU::Float opacity;

    // Of the glass's own colour.
    eacp::GPU::Float3 colourShare;

    // Of the surroundings, in the mirror image.
    eacp::GPU::Float3 mirroredShare;

    // Linear radiance.
    eacp::GPU::Float3 edgeGlow;
};
} // namespace blendiny::Render
