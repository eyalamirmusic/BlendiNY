#pragma once

#include "BuildingLook.h"

#include <eacp/Core/Maths/Vec.h>

#include <array>
#include <cstdint>

namespace blendiny::Shapes
{
// Each changes slowly. The same as Render::ScreenPattern.
enum class ScreenPattern : std::uint8_t
{
    // From the first colour at the foot, through the second, to the third.
    gradient,

    // Squares of the second and third colour, with the first between them.
    blocks,

    // Slanting, and as wide in every colour.
    stripes,

    // Made-up signs that run to the left over the first colour, as high as the
    // panel. For long, low ones.
    ticker
};

struct ScreenPicture
{
    bool operator==(const ScreenPicture&) const = default;

    ScreenPattern pattern = ScreenPattern::gradient;
    std::array<SrgbColour, 3> colours;
};

// The bright face of a sign, upright and seen from one side.
struct ScreenPanel
{
    ScreenPicture picture;

    // Metres. A bent one's width is measured along it.
    float width = 0.f;
    float height = 0.f;

    // The points of its lower edge in world metres, evenly spaced from left to right
    // as seen from outside.
    eacp::Vector<eacp::Maths::Vec3> foot;
};
} // namespace blendiny::Shapes
