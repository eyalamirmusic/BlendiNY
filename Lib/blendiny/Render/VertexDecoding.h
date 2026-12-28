#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// For varying colours. The centre of a pixel can lie outside a triangle that covers
// some of its samples: seen edge on, the colour there is far from the corners'.
inline constexpr auto insideTriangle = eacp::GPU::Interpolation::perspective(
    eacp::GPU::InterpolationSampling::Centroid);

eacp::GPU::Float3 linearFromSrgb(const eacp::GPU::Float3& encoded);

// The shader's side of packedNormal().
eacp::GPU::Float3 normalFromOctahedral(const eacp::GPU::Float2& packed);
} // namespace blendiny::Render
