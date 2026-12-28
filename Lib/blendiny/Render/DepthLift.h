#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// Scales the reversed depth of a point on a plane to that of the point which
// covers it on a plane `lift` higher.
eacp::GPU::Float depthScaleOf(const eacp::GPU::Float& lift,
                              const eacp::GPU::Float& eyeHeightAbovePlane);
} // namespace blendiny::Render
