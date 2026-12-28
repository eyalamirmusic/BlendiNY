// The steel is ported from districts/chrysler.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "MetalShader.h"

#include "GroundCover.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float3 steelTone(const Vec3& linear, const Float& strength)
{
    return float3(linear.x * strength, linear.y * strength, linear.z * strength);
}

Float raisedTo4th(const Float& value)
{
    auto squared = value * value;
    return squared * squared;
}

// What the steel mirrors, without the sun. `ray` is the mirrored view ray. The
// ripples of the city give way to their average where a pixel spans several.
Float3 mirroredSkyline(const Float3& ray,
                       const Float& alongWall,
                       const Float& height,
                       const Float& bendInPixel)
{
    constexpr auto averageStreak = 0.235f;
    constexpr auto averageGleam = 0.203f;

    auto ripplesShown = 1.f - smoothstep(0.02f, 0.07f, bendInPixel);
    auto dent = 0.005f * sin(alongWall * 11.2f)
                + 0.0035f * sin(6.97f * height + alongWall * 1.6f);
    auto lift = ray.y() + dent;

    auto ripple = sin(11.f * ray.x() + 14.f * ray.z() + dent)
                  + 0.5f * cos(21.f * ray.x() - 17.f * ray.z());
    auto streak =
        mix(averageStreak, pow(abs(sin(4.f * ripple)), 11.f), ripplesShown);
    auto gleam =
        mix(averageGleam, pow(abs(cos(1.75f * ripple)), 15.f), ripplesShown);
    auto shownRipple = ripple * ripplesShown;

    auto skyShare = smoothstep(-0.021f - bendInPixel,
                               0.061f + bendInPixel,
                               lift + 0.104f + 0.122f * shownRipple);
    auto city = steelTone({0.11f, 0.135f, 0.165f},
                          0.66f + 0.32f * shownRipple + 0.4f * streak);
    auto overhead = smoothstep(-0.07f, 0.925f, lift);
    auto sky = steelTone({0.938f, 0.98f, 1.f}, 1.f - overhead)
               + steelTone({0.125f, 0.241f, 0.401f}, overhead);

    return mix(city, sky, skyShare)
           + steelTone({0.234f, 0.157f, 0.108f}, gleam * (1.f - 0.78f * skyShare));
}
} // namespace

MetalShader::MetalShader()
{
    compile();
}

void MetalShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, placement)
    light.visit(visitor);
    shadow.visit(visitor);
}

void MetalShader::define()
{
    auto position = vertexInput(&MeshVertex::position);
    auto normal = vertexInput(&MeshVertex::normal);
    auto colour = vertexInput(&MeshVertex::colour);

    auto world = placement * float4(position, 1.f);
    auto worldNormal = placement * float4(normalFromOctahedral(normal), 0.f);
    auto clipPosition = viewProjection * world;
    setPosition(clipPosition);

    auto surfaceNormal = normalize(varying(worldNormal.xyz()));
    auto viewDepth = varying(clipPosition.w());
    auto place = varying(world.xyz());
    auto albedo = varying(linearFromSrgb(colour.xyz()), insideTriangle);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);
    auto radiance = radianceOf(albedo, surfaceNormal, place, sunVisibility);

    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}

Float3 MetalShader::radianceOf(const Float3& albedo,
                               const Float3& unitNormal,
                               const Float3& worldPosition,
                               const Float& sunVisibility) const
{
    constexpr auto metalness = 0.59f;
    constexpr auto reflectanceOfPaint = 0.04f;
    constexpr auto litShare = 0.369f;
    constexpr auto albedoOfSteel = 0.485f;

    auto bendInPixel = LightUniforms::bendInPixel(unitNormal);
    auto towardsEye = normalize(light.eye - worldPosition);
    auto facing = dot(unitNormal, towardsEye);
    auto ray = unitNormal * (2.f * facing) - towardsEye;
    auto alongWall =
        worldPosition.x() * unitNormal.z() - worldPosition.z() * unitNormal.x();

    auto glare = pow(max(dot(ray, light.towardsSun), 0.f), 50.f);
    auto mirrored = mirroredSkyline(ray, alongWall, worldPosition.y(), bendInPixel)
                    + steelTone({1.f, 0.895f, 0.771f}, 4.f * glare * sunVisibility);
    auto reflectance = 0.475f + 0.295f * raisedTo4th(1.f - abs(facing));

    auto facingReflectance =
        albedo * metalness + (1.f - metalness) * reflectanceOfPaint;
    auto lit = light.diffuse(albedo * (1.f - metalness), unitNormal, sunVisibility)
               + light.metalHighlight(
                   facingReflectance,
                   unitNormal,
                   worldPosition,
                   min(roughnessOf(GroundCover::Metal) + bendInPixel, 1.f),
                   sunVisibility);

    return lit * litShare + mirrored * albedo * (reflectance / albedoOfSteel);
}
} // namespace blendiny::Render
