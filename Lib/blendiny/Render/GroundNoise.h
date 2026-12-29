#pragma once

#include <eacp/GPU/GPU.h>

#include <cstdint>

namespace blendiny::Render
{
// Texels along each side of the noise texture, which repeats.
constexpr auto groundNoiseSize = 256;

constexpr auto groundNoiseSeed = std::uint32_t {8613};

// RGBA8 texels, row by row: the same on every run.
eacp::Vector<std::uint8_t> groundNoiseBytes(std::uint32_t seed = groundNoiseSeed);

// With mipmaps. Main thread only.
eacp::GPU::Texture makeGroundNoise(std::uint32_t seed = groundNoiseSeed);
} // namespace blendiny::Render
