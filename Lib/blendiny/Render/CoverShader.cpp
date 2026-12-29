// The iron's roughness and metalness and the colour of the cut are from parts/street.js in
// Blendi's Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "CoverShader.h"

#include "DepthLift.h"
#include "VertexDecoding.h"

#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Metres. More than MeshShader lifts SoHo's slabs.
constexpr auto depthLiftOfCovers = 0.012f;
} // namespace

CoverShader::CoverShader()
{
    compile();
}

void CoverShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, plates, plateSampler)
    light.visit(visitor);
    shadow.visit(visitor);
}

Float3 CoverShader::ironRadiance(const Float3& albedo,
                                 const Float3& unitNormal,
                                 const Float3& worldPosition,
                                 const Float& sunVisibility)
{
    constexpr auto roughness = 0.54f;
    constexpr auto metalness = 0.32f;
    constexpr auto reflectanceOfRust = 0.04f;

    // Metal this rough mirrors about the average of the sky.
    auto mirroredSky = albedo * light.skyIrradiance(unitNormal)
                       * (metalness * std::numbers::inv_pi_v<float>);

    return light.diffuse(albedo * (1.f - metalness), unitNormal, sunVisibility)
           + mirroredSky
           + light.metalHighlight(albedo * metalness
                                      + (1.f - metalness) * reflectanceOfRust,
                                  unitNormal,
                                  worldPosition,
                                  constant(roughness),
                                  sunVisibility);
}

void CoverShader::define()
{
    auto position = vertexInput(&CoverVertex::position);
    auto onAtlasAndIron = vertexInput(&CoverVertex::onAtlasAndIron);

    auto clipPosition = viewProjection * float4(position, 1.f);
    auto depthScale =
        depthScaleOf(constant(depthLiftOfCovers), light.eye.y() - position.y());
    setPosition(float4(clipPosition.x(),
                       clipPosition.y(),
                       clipPosition.z() * depthScale,
                       clipPosition.w()));

    auto place = varying(position);
    auto viewDepth = varying(clipPosition.w());
    auto plate = varying(onAtlasAndIron);
    auto up = float3(constant(0.f), constant(1.f), constant(0.f));
    auto sunVisibility = shadow.sunVisibility(*this, place, up, light.towardsSun);

    auto albedoOfIron = sample(plates, plateSampler, plate.xy()).xyz();
    auto iron = ironRadiance(albedoOfIron, up, place, sunVisibility);

    constexpr auto red = 32.f / 255.f;
    constexpr auto green = 31.f / 255.f;
    constexpr auto blue = 30.f / 255.f;
    auto cutColour =
        linearFromSrgb(float3(constant(red), constant(green), constant(blue)));
    auto cut = light.diffuse(cutColour, up, sunVisibility);

    auto radiance = mix(cut, iron, plate.z());
    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}
} // namespace blendiny::Render
