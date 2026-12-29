#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// What every pattern on the ground reads from the noise of makeGroundNoise(), at
// places on the street grid in metres. `pixel` is about half a pixel wide.
struct GroundNoiseTaps
{
    GroundNoiseTaps(const eacp::GPU::Texture2D& noise,
                    const eacp::GPU::Float2& place,
                    const eacp::GPU::Float& pixel);

    // Even where a pixel covers many texels. `offset` counts in texels.
    static eacp::GPU::Float4 tapAt(const eacp::GPU::Texture2D& noise,
                                   const eacp::GPU::Float2& place,
                                   const eacp::GPU::Float& pixel,
                                   float texelsPerMetre,
                                   float offset = 0.f);

    eacp::GPU::Float4 large;
    eacp::GPU::Float4 wear;
    eacp::GPU::Float4 grain;
    eacp::GPU::Float4 chips;
    eacp::GPU::Float4 grit;
    eacp::GPU::Float damp;
    eacp::GPU::Float patina;
};

// The four random numbers of one cell of a pattern.
eacp::GPU::Float4 groundCellNoise(const eacp::GPU::Texture2D& noise,
                                  const eacp::GPU::Float2& cell);

// A line that keeps its average darkness when it is thinner than a pixel.
eacp::GPU::Float groundLineAt(const eacp::GPU::Float& distance,
                              const eacp::GPU::Float& halfWidth,
                              const eacp::GPU::Float& pixel);
eacp::GPU::Float groundLineAt(const eacp::GPU::Float& distance,
                              float halfWidth,
                              const eacp::GPU::Float& pixel);
} // namespace blendiny::Render
