#include "WaterShader.h"

#include <EACPModelsBlocks/Shading/Shading.h>
#include <EACPModelsBlocks/Water/WaterOptics.h>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::WindWaveSample;
namespace Shading = EACPModels::Blocks::Shading;

namespace
{
constexpr auto smoothestRoughness = 0.232f;
constexpr auto smoothestPondRoughness = 0.21f;

// Waves hide one another near the horizon, so the mean of what shows there
// faces the eye more than the flat surface does.
Float shareReflected(const Float3& normal, const Float3& towardsEye)
{
    auto facing = clamp(dot(normal, towardsEye), 0.f, 1.f);
    auto steepness = clamp(towardsEye.y(), 0.f, 1.f);
    auto nearHorizon = 1.f - smoothstep(0.015f, 0.31f, steepness);
    auto softened =
        clamp(facing + 0.1f * nearHorizon + 0.69f * max(steepness - facing, 0.f),
              0.f,
              1.f);

    return 0.022f + 0.68f * pow(1.f - softened, 5.f);
}

Float shareOfMergedWaves(const Float3& towardsEye, const Float& distanceToEye)
{
    auto farAway = smoothstep(18.f, 117.f, distanceToEye);
    auto grazing = 1.f - smoothstep(0.038f, 0.24f, towardsEye.y());

    return 0.56f * farAway * grazing;
}

Float shareReflectedByPond(const Float3& normal, const Float3& towardsEye)
{
    constexpr auto tiltSeen = 0.52f;

    auto steepness = clamp(towardsEye.y(), 0.f, 1.f);
    auto tiltTowardsEye = dot(normal, towardsEye) - steepness;
    auto facing = clamp(steepness + 0.027f + tiltSeen * tiltTowardsEye, 0.f, 1.f);

    return 0.043f + 0.87f * pow(1.f - facing, 4.63f);
}
} // namespace

WaterShader::WaterShader(WaterKind kindToDraw)
    : kind(kindToDraw)
{
    compile();
}

void WaterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye)
    visitor("waterSwell", swell.waves);
    visitor("waterSwellHeading", swell.heading);
    visitor("waterChop", chop.waves);
    visitor("waterChopHeading", chop.heading);
    light.visit(visitor);
    shadow.visit(visitor);
}

// Gusts some 120 m wide bend the crests and vary their height. Without them the
// few longest waves cross in a regular grid when seen from the air. Like the
// waves, they fade out where a pixel is too wide to show them.
WindWaveSample WaterShader::wavesAt(const Float2& place) const
{
    constexpr auto gustsPerMetre = 1.f / 120.f;
    constexpr auto gustChangesPerSecond = 0.02f;
    constexpr auto bendInMetres = 14.f;

    auto across = dfdx(place);
    auto down = dfdy(place);

    auto metresPerPixel = length(across) + length(down);
    auto shown = 1.f - smoothstep(30.f, 110.f, metresPerPixel);

    auto gustPlace = float3(place.x() * gustsPerMetre,
                            swell.waves.z() * gustChangesPerSecond,
                            place.y() * gustsPerMetre);
    auto elsewhere =
        float3(gustPlace.x() + 17.f, gustPlace.y() + 5.f, gustPlace.z() + 31.f);
    auto first = shown * (Shading::quickValueNoise(gustPlace) - 0.5f);
    auto second = shown * (Shading::quickValueNoise(elsewhere) - 0.5f);

    auto bent = place + float2(first, second) * bendInMetres;
    auto gust = 1.f + 0.7f * first;

    auto longWaves = swell.sampleAt(bent, across, down);
    auto shortWaves = chop.sampleAt(bent, across, down);

    return {(longWaves.slope + shortWaves.slope) * gust,
            (longWaves.lostVariance + shortWaves.lostVariance) * (gust * gust)};
}

Float3 WaterShader::constantColour(const Vec3& linear)
{
    return float3(constant(linear.x), constant(linear.y), constant(linear.z));
}

Float3 WaterShader::reflectionTowards(const Float3& unitRay)
{
    constexpr auto farBank = Vec3 {0.014f, 0.024f, 0.039f};
    auto aboveTheBank = smoothstep(-0.087f, 0.264f, unitRay.y());

    return mix(constantColour(farBank),
               light.sky.radianceTowards(unitRay),
               aboveTheBank)
           * 0.841f;
}

Float3 WaterShader::bodyRadiance(const Float3& normal, const Float& sunVisibility)
{
    constexpr auto suspendedSilt = Vec3 {0.022f, 0.036f, 0.04f};
    auto sunlit = Shading::lambert(normal, light.towardsSun) * sunVisibility;

    return constantColour(suspendedSilt) * (0.77f + 0.36f * sunlit);
}

Float3 WaterShader::pondReflectionTowards(const Float3& unitRay)
{
    constexpr auto leavesOnTheBank = Vec3 {0.048f, 0.075f, 0.032f};
    constexpr auto tint = Vec3 {0.83f, 0.879f, 0.802f};
    auto aboveTheBank = smoothstep(-0.012f, 0.072f, unitRay.y());

    return mix(constantColour(leavesOnTheBank),
               light.sky.radianceTowards(unitRay),
               aboveTheBank)
           * constantColour(tint);
}

Float3 WaterShader::pondBodyRadiance(const Float2& place,
                                     const Float& tannin,
                                     const Float& sunVisibility)
{
    constexpr auto murkyClear = Vec3 {0.016f, 0.055f, 0.046f};
    constexpr auto brightClear = Vec3 {0.036f, 0.092f, 0.083f};
    constexpr auto murkyBrown = Vec3 {0.034f, 0.056f, 0.014f};
    constexpr auto brightBrown = Vec3 {0.083f, 0.121f, 0.031f};
    constexpr auto patchesPerMetre = 1.f / 48.f;

    auto patches = Shading::quickValueNoise(float3(
        place.x() * patchesPerMetre, constant(0.f), place.y() * patchesPerMetre));
    auto brightness = clamp(0.55f + 0.65f * (patches - 0.5f), 0.f, 1.f);

    auto murky = mix(constantColour(murkyClear), constantColour(murkyBrown), tannin);
    auto bright =
        mix(constantColour(brightClear), constantColour(brightBrown), tannin);

    return mix(murky, bright, brightness) * (0.44f + 0.56f * sunVisibility);
}

Float3 WaterShader::sunGlint(const Float3& normal,
                             const Float3& towardsEye,
                             const Float& lostVariance)
{
    auto smoothest =
        kind == WaterKind::Pond ? smoothestPondRoughness : smoothestRoughness;
    auto roughness =
        EACPModels::Blocks::roughnessWithSlopes(constant(smoothest), lostVariance);
    auto halfway = normalize(towardsEye + light.towardsSun);
    auto facing = clamp(dot(halfway, towardsEye), 0.f, 1.f);
    auto fresnel = 0.021f + 0.92f * pow(1.f - facing, 5.f);

    return light.sunLight
           * (fresnel
              * Shading::waterGlint(
                  normal, towardsEye, light.towardsSun, roughness));
}

void WaterShader::define()
{
    constexpr auto mergedWaves = Vec3 {0.053f, 0.086f, 0.123f};

    auto position = vertexInput(&MeshVertex::position);
    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(clipPosition);

    auto surface = varying(position);
    auto viewDepth = varying(clipPosition.w());

    auto waves = wavesAt(float2(surface.x(), surface.z()));
    auto normal = normalize(float3(-waves.slope.x(), 1.f, -waves.slope.y()));

    auto toEye = eye - surface;
    auto towardsEye = normalize(toEye);

    auto stillSurfaceNormal = float3(constant(0.f), constant(1.f), constant(0.f));
    auto sunVisibility =
        shadow.sunVisibility(*this, surface, stillSurfaceNormal, light.towardsSun);

    auto reflected = reflect(-towardsEye, normal);
    auto glint = sunGlint(normal, towardsEye, waves.lostVariance) * sunVisibility;

    auto show = [&](const Float3& radiance)
    { setFragment(float4(light.throughAir(radiance, surface, viewDepth), 1.f)); };

    if (kind == WaterKind::Pond)
    {
        auto tannin = varying(vertexInput(&MeshVertex::colour).x());
        auto place = float2(surface.x(), surface.z());

        show(mix(pondBodyRadiance(place, tannin, sunVisibility),
                 pondReflectionTowards(reflected),
                 shareReflectedByPond(normal, towardsEye))
             + glint);
        return;
    }

    auto river = mix(bodyRadiance(normal, sunVisibility),
                     reflectionTowards(reflected),
                     shareReflected(normal, towardsEye))
                 + glint;

    show(mix(river,
             constantColour(mergedWaves),
             shareOfMergedWaves(towardsEye, length(toEye))));
}
} // namespace blendiny::Render
