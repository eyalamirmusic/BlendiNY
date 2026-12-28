#pragma once

#include <blendiny/Render/BakedLight.h>
#include <blendiny/Render/Light.h>

namespace RenderTests
{
using blendiny::Render::Vec3;

// As Enclosure.
struct ExpectedEnclosure
{
    float hiddenSky = 0.f;
    float hiddenSkyline = 0.f;
    float openingToSun = 0.f;
    float indoors = 0.f;
};

// As SeenLight.
struct LitSurface
{
    Vec3 radiance;
    float depth = 0.f;
    float normalHeight = 0.f;
    float flatness = 1.f;
};

// The original's formulas in plain C++, against which the shader is checked.
ExpectedEnclosure expectedEnclosure(const blendiny::Render::BakedMapLevels& roofs,
                                    const Vec3& position,
                                    const Vec3& normal);
Vec3 expectedBouncedLight(const blendiny::Render::BakedMapLevels& map,
                          const Vec3& position,
                          const Vec3& normal);
Vec3 expectedLightWithin(const ExpectedEnclosure& enclosure,
                         const LitSurface& surface,
                         const Vec3& bounced,
                         float aloft);
} // namespace RenderTests
