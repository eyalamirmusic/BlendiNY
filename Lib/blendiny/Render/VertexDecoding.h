#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
eacp::GPU::Float3 linearFromSrgb(const eacp::GPU::Float3& encoded);

// The shader's side of packedNormal().
eacp::GPU::Float3 normalFromOctahedral(const eacp::GPU::Float2& packed);
} // namespace blendiny::Render
