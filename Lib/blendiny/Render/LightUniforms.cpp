#include "LightUniforms.h"

#include "SceneRadiance.h"

#include <EACPModelsBlocks/Shading/Shading.h>

#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;
namespace Shading = EACPModels::Blocks::Shading;

namespace
{
Float widenedByBends(const Float& roughness, const Float3& unitNormal)
{
    constexpr auto smoothest = 0.0525f;

    return min(max(roughness, smoothest) + LightUniforms::bendInPixel(unitNormal),
               1.f);
}

// Without Fresnel's share.
struct MirroredLobe
{
    Float share;

    // 0 where the light comes back the way it went, 1 where it only grazes.
    Float grazing;
};

// The GGX distribution and height-correlated Smith visibility.
MirroredLobe mirroredLobe(const Float3& unitNormal,
                          const Float3& towardsSun,
                          const Float3& towardsEye,
                          const Float& roughness)
{
    constexpr auto smallestDivisor = 1e-6f;

    auto between = towardsSun + towardsEye;
    auto halfway = between / sqrt(max(dot(between, between), smallestDivisor));

    auto facingSun = max(dot(unitNormal, towardsSun), 0.f);
    auto facingEye = max(dot(unitNormal, towardsEye), 0.f);
    auto facingHalfway = max(dot(unitNormal, halfway), 0.f);
    auto awayFromHalfway = 1.f - max(dot(towardsEye, halfway), 0.f);

    auto alpha = roughness * roughness;
    auto alphaSquared = alpha * alpha;
    auto lobe = 1.f - facingHalfway * facingHalfway * (1.f - alphaSquared);
    auto distribution = alphaSquared * std::numbers::inv_pi_v<float> / (lobe * lobe);

    auto spread = [&](const Float& facing)
    { return sqrt(alphaSquared + (1.f - alphaSquared) * facing * facing); };

    auto visibility =
        0.5f
        / max(facingSun * spread(facingEye) + facingEye * spread(facingSun),
              smallestDivisor);

    return {distribution * visibility, awayFromHalfway};
}

// Schlick's approximation, for what is no metal.
Float fresnelShare(const Float& grazing)
{
    constexpr auto facingReflectance = 0.04f;

    auto squared = grazing * grazing;
    return facingReflectance
           + (1.f - facingReflectance) * squared * squared * grazing;
}
} // namespace

void LightUniforms::visit(ShaderVisitor& visitor)
{
    visitor("lightEye", eye);
    visitor("lightTowardsSun", towardsSun);
    visitor("lightSun", sunLight);
    visitor("lightSky", skyLight);
    visitor("lightGround", groundLight);
    visitor("lightHighlightStrength", highlightStrength);
    visitor("lightFog", fogColour);
    visitor("lightFogDensity", fogDensity);
    visitor("lightHorizonFadeStart", horizonFadeStart);
    visitor("lightHorizonFadeEnd", horizonFadeEnd);
    sky.visit(visitor);
}

void LightUniforms::set(const Light& light)
{
    eye = light.eye;
    towardsSun = light.towardsSun;
    sunLight = light.sunColour * light.sunIntensity;
    skyLight = light.skyColour * light.hemisphereIntensity;
    groundLight = light.groundColour * light.hemisphereIntensity;
    highlightStrength = light.highlightStrength;
    fogColour = light.fogColour;
    fogDensity = light.fogDensity;
    horizonFadeStart = light.horizonFadeStart;
    horizonFadeEnd = light.horizonFadeEnd;
    sky.set(light);
}

Float3 LightUniforms::sunIrradiance(const Float3& unitNormal,
                                    const Float& sunVisibility) const
{
    return sunLight * (Shading::lambert(unitNormal, towardsSun) * sunVisibility);
}

Float3 LightUniforms::skyIrradiance(const Float3& unitNormal) const
{
    return Shading::hemisphereAmbient(unitNormal, skyLight, groundLight);
}

Float3 LightUniforms::diffuse(const Float3& albedo,
                              const Float3& unitNormal,
                              const Float& sunVisibility) const
{
    return albedo
           * (sunIrradiance(unitNormal, sunVisibility) + skyIrradiance(unitNormal))
           * std::numbers::inv_pi_v<float>;
}

Float3 LightUniforms::sunHighlight(const Float3& unitNormal,
                                   const Float3& worldPosition,
                                   const Float& roughness,
                                   const Float& sunVisibility) const
{
    auto lobe = mirroredLobe(unitNormal,
                             towardsSun,
                             normalize(eye - worldPosition),
                             widenedByBends(roughness, unitNormal));
    auto share = lobe.share * fresnelShare(lobe.grazing);

    return sunIrradiance(unitNormal, sunVisibility) * (share * highlightStrength);
}

Float3 LightUniforms::metalHighlight(const Float3& facingReflectance,
                                     const Float3& unitNormal,
                                     const Float3& worldPosition,
                                     const Float& roughness,
                                     const Float& sunVisibility) const
{
    auto lobe = mirroredLobe(
        unitNormal, towardsSun, normalize(eye - worldPosition), roughness);
    auto squared = lobe.grazing * lobe.grazing;
    auto fresnel = facingReflectance
                   + (1.f - facingReflectance) * (squared * squared * lobe.grazing);

    return sunIrradiance(unitNormal, sunVisibility) * fresnel
           * (lobe.share * highlightStrength);
}

Float3 LightUniforms::partlyMetal(const Float3& albedo,
                                  const Float& metalness,
                                  const Float3& unitNormal,
                                  const Float3& worldPosition,
                                  const Float& roughness,
                                  const Float& sunVisibility,
                                  const Float& highlightShare) const
{
    constexpr auto reflectanceWithoutMetal = 0.04f;

    auto mirroredSky = albedo * skyIrradiance(unitNormal)
                       * (metalness * std::numbers::inv_pi_v<float>);

    return diffuse(albedo * (1.f - metalness), unitNormal, sunVisibility)
           + mirroredSky
           + metalHighlight(albedo * metalness
                                + (1.f - metalness) * reflectanceWithoutMetal,
                            unitNormal,
                            worldPosition,
                            widenedByBends(roughness, unitNormal),
                            sunVisibility * highlightShare);
}

Float LightUniforms::bendInPixel(const Float3& unitNormal)
{
    auto bend = max(abs(dfdx(unitNormal)), abs(dfdy(unitNormal)));
    return max(max(bend.x(), bend.y()), bend.z());
}

Float3 LightUniforms::fogged(const Float3& radiance, const Float& viewDepth) const
{
    auto thickness = fogDensity * viewDepth;
    auto clearShare = exp(0.f - thickness * thickness);

    return mix(fogColour, radiance, clearShare);
}

Float3 LightUniforms::throughAir(const Float3& radiance,
                                 const Float3& worldPosition,
                                 const Float& viewDepth) const
{
    constexpr auto mostFaded = 0.978f;

    auto fromEye = worldPosition - eye;
    auto alongTheFade =
        (length(fromEye) - horizonFadeStart) / (horizonFadeEnd - horizonFadeStart);
    auto faded = mostFaded * smoothstep(0.f, 1.f, alongTheFade);
    auto skyBehind = sky.radianceTowards(normalize(fromEye));

    return storedInScene(mix(fogged(radiance, viewDepth), skyBehind, faded));
}
} // namespace blendiny::Render
