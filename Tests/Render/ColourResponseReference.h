#pragma once

#include <blendiny/Render/Light.h>

namespace RenderTests
{
using blendiny::Render::Vec3;

// All that the response to one pixel depends on.
struct SeenPixel
{
    // Linear.
    Vec3 radiance;

    // As in NearbyLight.
    float nearbyBrightness = 0.f;
    Vec3 glow;

    // In metres along the view axis.
    float depth = 0.f;

    // Of unit length, in the world.
    Vec3 ray;
    Vec3 normal;

    // As in SurfaceFacing.
    float flatness = 1.f;
};

// The original's formulas in plain C++, against which the shader is checked.
Vec3 expectedLocalContrast(const SeenPixel& pixel,
                           const blendiny::Render::Light& light);
Vec3 expectedResponse(const SeenPixel& pixel, const blendiny::Render::Light& light);

float luminanceOf(const Vec3& colour);

// As NearbyLight::brightness, where every place has this radiance.
float uniformBrightness(const Vec3& radiance);
} // namespace RenderTests
