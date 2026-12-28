#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// Jimenez's interleaved gradient noise: from 0 up to 1, evenly spread over any
// few neighbouring pixels.
eacp::GPU::Float ditherAt(const eacp::GPU::Float2& pixel);
} // namespace blendiny::Render
