#pragma once

#include "Mesh.h"

#include <eacp/Core/Maths/Vec.h>

#include <array>
#include <cstdint>
#include <span>

namespace blendiny::Render
{
enum class ScreenPattern : std::uint8_t
{
    Gradient,
    Blocks,
    Stripes,
    Ticker
};

struct ScreenLook
{
    ScreenPattern pattern = ScreenPattern::Gradient;

    // sRGB; alpha is unused.
    std::array<Color, 3> colours {};

    // Panels with different seeds change at different times.
    std::uint8_t seed = 0;
};

struct ScreenVertex
{
    // World metres.
    Vec3 position;

    // Metres from the panel's lower left corner, across and up.
    eacp::Maths::Vec2 onPanel;

    // The panel's width and height in metres.
    eacp::Maths::Vec2 panelSize;

    // sRGB, then the ScreenPattern as a whole byte.
    eacp::GPU::UNorm8x4 firstColourAndPattern;

    // sRGB, then the seed.
    eacp::GPU::UNorm8x4 secondColourAndSeed;

    eacp::GPU::UNorm8x4 thirdColour;
};

static_assert(sizeof(ScreenVertex) == 40);

// The bright faces of signs. Touches no GPU, so it can be built on any thread.
struct ScreenMesh
{
    // An upright panel over a line of evenly spaced points in world metres, from
    // left to right as seen from outside. `size` is in metres, across and up.
    void addPanel(const ScreenLook& look,
                  const eacp::Maths::Vec2& size,
                  std::span<const Vec3> foot);

    eacp::Vector<ScreenVertex> vertices;

    // Triangles are counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;

    // Of the vertices.
    Bounds bounds;
};
} // namespace blendiny::Render
