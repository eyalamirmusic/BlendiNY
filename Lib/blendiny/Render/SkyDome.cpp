#include "SkyDome.h"

#include "SceneRadiance.h"
#include "SceneTarget.h"

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto skyDepth = 0.f;

// Of the distance between unit rays.
constexpr auto sunDiscRadius = 0.0047f;
constexpr auto sunEdgeInPixels = 0.53f;
constexpr auto narrowestSunEdge = 0.000016f;

Vec3 rowOf(const Mat4& matrix, int row)
{
    return {matrix.at(0, row), matrix.at(1, row), matrix.at(2, row)};
}

constexpr auto turnsPerRadian = 0.5f * std::numbers::inv_pi_v<float>;
constexpr auto quarterTurnsPerRadian = 2.f * std::numbers::inv_pi_v<float>;

Texture textureOf(const World::SkyPhoto& photo)
{
    const auto descriptor = TextureDescriptor {
        .width = photo.width, .height = photo.height, .mipmapped = true};

    return Device::shared().makeTexture(descriptor, photo.texels.data());
}

Sampler panoramaSampler()
{
    auto descriptor = SamplerDescriptor {};
    descriptor.addressU = SamplerAddressMode::Repeat;
    descriptor.minFilter = SamplerFilter::Linear;
    descriptor.magFilter = SamplerFilter::Linear;
    descriptor.mipFilter = SamplerMipFilter::Linear;

    return Device::shared().makeSampler(descriptor);
}

// The step between neighbouring pixels, the short way round the panorama.
Float2 withoutWholeTurns(const Float2& step)
{
    return float2(step.x() - floor(step.x() + 0.5f), step.y());
}

Float3 radianceInPhoto(const Float4& texel)
{
    return (exp2(6.f * texel.xyz()) - 1.f) * 0.25f;
}
} // namespace

SkyShader::SkyShader()
{
    compile();
}

void SkyShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor,
                    rayAtCentre,
                    rayPerX,
                    rayPerY,
                    photo,
                    photoSampler,
                    photoTurn,
                    sunPitch,
                    photoSunPitch)
    sky.visit(visitor);
}

Float2 SkyShader::photoPlaceOf(const Float3& ray) const
{
    constexpr auto cloudLift = 1.186f;

    auto lifted = normalize(float3(ray.x(), ray.y() * cloudLift, ray.z()));
    auto pitch = acos(clamp(lifted.y(), 0.f, 1.f)) * quarterTurnsPerRadian;
    auto aboveSun = pitch * photoSunPitch / sunPitch;
    auto belowSun = photoSunPitch
                    + (pitch - sunPitch) * (1.f - photoSunPitch) / (1.f - sunPitch);

    return float2(atan2(lifted.z(), lifted.x()) * turnsPerRadian + photoTurn,
                  select(pitch < sunPitch, aboveSun, belowSun));
}

SkyShader::Clouds SkyShader::cloudsTowards(const Float3& ray) const
{
    auto place = photoPlaceOf(ray);
    auto photographed = radianceInPhoto(sampleGrad(photo,
                                                   photoSampler,
                                                   place,
                                                   withoutWholeTurns(dfdx(place)),
                                                   withoutWholeTurns(dfdy(place))));

    auto height = max(ray.y(), 0.f);
    auto nearHorizon = 1.f - smoothstep(0.067f, 0.245f, height);
    auto greyness = photographed.x() / max(photographed.z(), 0.015f);
    auto cloud = smoothstep(
        0.627f + 0.153f * nearHorizon, 0.958f + 0.037f * nearHorizon, greyness);
    auto tone = 0.042f + photographed.y() / (1.22f + 0.86f * photographed.y());

    return {.radiance = float3(tone * 0.924f, tone * 0.947f, tone * 1.003f),
            .cover = cloud * smoothstep(0.028f, 0.176f, height)};
}

Float3 SkyShader::sunDiscTowards(const Float3& ray) const
{
    auto fromCentre = distance(ray, sky.towardsSun);
    auto edge = max(sunEdgeInPixels * length(fwidth(ray)), narrowestSunEdge);
    auto disc =
        1.f - smoothstep(sunDiscRadius - edge, sunDiscRadius + edge, fromCentre);
    auto halo = 2.64f * exp2(-63.f * fromCentre);
    auto aboveHorizon = smoothstep(-0.008f, 0.006f, ray.y());
    auto strength = aboveHorizon * (34.f * disc + halo);

    return float3(strength, strength * 0.91f, strength * 0.724f);
}

void SkyShader::define()
{
    auto corner = vertexInput(&EACPModels::Blocks::FullscreenCornerVertex::position);
    setPosition(float4(corner, skyDepth, 1.f));

    auto ray = normalize(
        varying(rayAtCentre + rayPerX * corner.x() + rayPerY * corner.y()));

    auto clouds = cloudsTowards(ray);
    auto sunShare = 1.f - 0.72f * clouds.cover;
    auto air = mix(sky.airTowards(ray), clouds.radiance, 0.784f * clouds.cover);
    auto sun = (sky.glowTowards(ray) + sunDiscTowards(ray)) * sunShare;

    setFragment(float4(storedInScene(air + sun), 1.f));
}

SkyDome::SkyDome(int sampleCount, const World::SkyPhoto& photo)
    : photoTexture(textureOf(photo))
{
    setLight(lightAt({}, 0.f));
    placePhoto(photo);
    shader.photoSampler = panoramaSampler();
    shader.setVertices(EACPModels::Blocks::fullscreenCorners);

    auto descriptor = RenderPipelineDescriptor {};
    descriptor.colorFormat = pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = DepthCompare::GreaterEqual;
    descriptor.depthWrite = false;

    shader.prepare(descriptor);
}

void SkyDome::placePhoto(const World::SkyPhoto& photo)
{
    const auto towardsSun = lightAt({}, 0.f).towardsSun;
    const auto sunTurn = std::atan2(towardsSun.z, towardsSun.x) * turnsPerRadian;
    const auto photoSunTurn = ((float) photo.sunColumn + 0.5f) / (float) photo.width;

    shader.photoTurn = photoSunTurn - sunTurn;
    shader.sunPitch = std::acos(towardsSun.y) * quarterTurnsPerRadian;
    shader.photoSunPitch = ((float) photo.sunRow + 0.5f) / (float) photo.height;
}

void SkyDome::setLight(const Light& light)
{
    shader.sky.set(light);
}

void SkyDome::draw(RenderPass& pass, const Mat4& viewProjection)
{
    // The ray through (x, y) has clip.x = x * clip.w and clip.y = y * clip.w, so
    // it is at right angles to both (rowX - x * rowW) and (rowY - y * rowW).
    const auto rowX = rowOf(viewProjection, 0);
    const auto rowY = rowOf(viewProjection, 1);
    const auto rowW = rowOf(viewProjection, 3);

    shader.rayAtCentre = cross(rowY, rowX);
    shader.rayPerX = cross(rowW, rowY);
    shader.rayPerY = cross(rowX, rowW);
    shader.photo = photoTexture;

    pass.draw(shader);
}
} // namespace blendiny::Render
