#pragma once

#include <eacp/GPU/GPU.h>

#include <cstdint>

namespace blendiny::Render
{
// The patterns cast into iron covers, in their order from left to right in the atlas.
enum class CoverPlate
{
    Sewer,
    Water,
    Electric
};

constexpr auto numCoverPlates = 3;

// Texels along each side of a plate. The iron reaches to the middle of each side.
constexpr auto coverPlateSize = 384;

// sRGB texels with alpha 1, row by row from the top of the lettering, with all plates
// side by side. The same on every run and every system.
eacp::Vector<std::uint8_t> coverPlateBytes();

// With every smaller level. Slow, but safe to call from any thread.
eacp::GPU::MipChain coverPlateLevels();

// Main thread only.
struct CoverPlateTexture
{
    // From coverPlateLevels().
    explicit CoverPlateTexture(const eacp::GPU::MipChain& levels);

    // Samples come out in linear light.
    eacp::GPU::Texture atlas;

    // For views along the ground.
    eacp::GPU::Sampler sampler;
};
} // namespace blendiny::Render
