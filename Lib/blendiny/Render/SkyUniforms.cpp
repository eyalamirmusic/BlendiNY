#include "SkyUniforms.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

void SkyUniforms::visit(ShaderVisitor& visitor)
{
    visitor("skyTowardsSun", towardsSun);
    visitor("skyHorizon", horizon);
    visitor("skyZenith", zenith);
    visitor("skyFog", fogColour);
    visitor("skyHorizonHalvings", horizonHalvings);
}

void SkyUniforms::set(const Light& light)
{
    towardsSun = light.towardsSun;
    horizon = light.horizon;
    zenith = light.zenith;
    fogColour = light.fogColour;
    horizonHalvings = light.horizonHalvings;
}

Float SkyUniforms::facingSun(const Float3& unitRay) const
{
    return clamp(dot(unitRay, towardsSun), 0.f, 1.f);
}

Float3 SkyUniforms::radianceTowards(const Float3& unitRay) const
{
    return airTowards(unitRay) + glowTowards(unitRay);
}

Float3 SkyUniforms::glowTowards(const Float3& unitRay) const
{
    auto facing = facingSun(unitRay);
    auto wide = pow(facing, 19.f);
    auto narrow = pow(facing, 76.f);
    auto strength = 0.313f * wide + 1.61f * narrow;

    return float3(strength, strength * 0.946f, strength * 0.792f);
}

Float3 SkyUniforms::airTowards(const Float3& unitRay) const
{
    auto facing = facingSun(unitRay);
    auto height = max(unitRay.y(), 0.f);
    auto horizonShare = exp2(-horizonHalvings * height);
    auto midSky = 4.f * horizonShare * (1.f - horizonShare);
    auto belowHorizon = smoothstep(0.005f, 0.078f, -unitRay.y());
    auto corona = 0.85f * facing * facing * facing;

    auto gradient = mix(zenith, horizon, horizonShare)
                    + float3(0.f, midSky * 0.009f, midSky * 0.034f);

    return mix(gradient, fogColour, 0.192f * belowHorizon)
           + float3(corona * 0.154f, corona * 0.145f, corona * 0.143f);
}
} // namespace blendiny::Render
