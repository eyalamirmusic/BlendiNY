#pragma once

#include <eacp/GPU/GPU.h>

#include <cstdint>

namespace blendiny::Render
{
// Texels along each side of the noise texture, which repeats.
constexpr auto groundNoiseSize = 256;

// RGBA8 texels, row by row: the same on every run.
eacp::Vector<std::uint8_t> groundNoiseBytes();

// With mipmaps. Main thread only.
eacp::GPU::Texture makeGroundNoise();
} // namespace blendiny::Render
