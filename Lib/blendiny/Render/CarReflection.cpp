// Ported from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarReflection.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

CarReflection::CarReflection(const LightUniforms& light,
                             const Float3& unitNormal,
                             const Float3& position)
{
    auto towardsEye = normalize(light.eye - position);
    auto facing = dot(unitNormal, towardsEye);
    auto ray = unitNormal * (2.f * facing) - towardsEye;

    // Greyer than the sky that lights them. The darkest road is right below the car.
    auto daylight = light.skyLight.y();
    auto grey = float3(0.92f * daylight, 0.96f * daylight, 1.04f * daylight);
    auto road = grey * mix(0.04f, 0.13f, smoothstep(-0.81f, -0.18f, ray.y()));
    auto fronts = grey * 0.15f;
    auto above =
        mix(fronts, light.sky.airTowards(ray), smoothstep(0.1f, 0.5f, ray.y()));
    auto aside = 1.f - clamp(facing, 0.f, 1.f);

    surroundings = mix(road, above, smoothstep(-0.31f, 0.007f, ray.y()));
    glint = aside * aside * aside * aside;
    upwards = smoothstep(-0.68f, 0.41f, ray.y());
}

Float3 CarReflection::inDarkGlass() const
{
    return surroundings * (0.22f * (0.71f + 1.93f * glint));
}
} // namespace blendiny::Render
