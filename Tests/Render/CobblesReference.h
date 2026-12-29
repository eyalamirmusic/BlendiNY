#pragma once

#include <blendiny/Render/GroundTextures.h>
#include <blendiny/Render/Mesh.h>

namespace RenderTests
{
// The original's cobbles in plain C++, against which the shader is checked: linear
// colour, seen from so close that nothing has faded, on Greene Street between Broome and
// Spring Street. Leaves out what the port does, such as wheel tracks.
blendiny::Render::Vec3 expectedCobbles(
    const blendiny::Render::GroundTextureLevels& scans, float x, float z);

// The share of asphalt in that colour.
float expectedAsphaltShare(const blendiny::Render::GroundTextureLevels& scans,
                           float x,
                           float z);
} // namespace RenderTests
