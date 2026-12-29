#pragma once

#include <eacp/GPU/GPU.h>

#include <cstdint>

namespace blendiny::Render
{
// The iron covers of the streets outside SoHo, in their order in the atlas: two in the
// upper row, then two in the lower one.
enum class CityCasting
{
    Sewer,
    Electric,

    // Square, for sidewalks.
    Hatch,

    Water
};

constexpr auto numCityCastings = 4;

// Texels along each side.
constexpr auto cityCastingSize = 256;
constexpr auto cityCastingAtlasSize = 2 * cityCastingSize;

// A round cover's radius, as a share of the atlas's side.
constexpr auto cityCastingRadius = 0.231f;

// Red is how high the iron stands, from the deepest grooves at 0 to the polished tread at
// 1. Blue is how thick chalk lies in four drawings of a utility's marks, one in each
// casting's place. Green is 0 and alpha 1. Row by row from the top of the lettering, and
// the same on every run and every system.
eacp::Vector<std::uint8_t> cityCastingBytes();

// With every smaller level. Safe to call from any thread.
eacp::GPU::MipChain cityCastingLevels();
} // namespace blendiny::Render
