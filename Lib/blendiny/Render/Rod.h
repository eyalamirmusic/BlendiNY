#pragma once

#include "Mesh.h"

#include <optional>

namespace blendiny::Render
{
enum class RodShape : std::uint8_t
{
    Round,
    Square
};

// A straight cable, bar or thin beam with open ends.
struct Rod
{
    // World metres, along its axis.
    Vec3 from;
    Vec3 to;

    // Metres: the diameter of a round rod, the side of a square one.
    float thickness = 0.1f;

    // What it changes to between rodThicknessEaseStart and rodThicknessEaseEnd. As
    // thickness when empty; at 0 the rod disappears and casts no shadow.
    std::optional<float> farThickness {};

    // sRGB.
    Color colour = Color::white();

    RodShape shape = RodShape::Round;

    // Of a square rod: the direction one of its sides roughly faces.
    Vec3 facing {0.f, 1.f, 0.f};
};

// Metres from the eye to either end of a rod.
inline constexpr auto rodThicknessEaseStart = 190.f;
inline constexpr auto rodThicknessEaseEnd = 665.f;

// A rod as the GPU reads it.
struct RodInstance
{
    // `rod` must have a length.
    static RodInstance from(const Rod& rod);

    Vec3 start;
    Vec3 end;

    // sRGB; the alpha is 1 for a square rod and 0 for a round one.
    eacp::GPU::UNorm8x4 colourAndShape;

    // Metres, near and far.
    eacp::GPU::Float16x2 thicknesses;

    // Unit length and across the rod. Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 facing;
};

static_assert(sizeof(RodInstance) == 36);
} // namespace blendiny::Render
