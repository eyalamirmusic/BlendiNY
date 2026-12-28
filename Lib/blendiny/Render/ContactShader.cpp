#include "ContactShader.h"

#include "ContactShade.h"
#include "SceneRadiance.h"

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>
#include <EACPModelsBlocks/Program/ShaderHelpers.h>

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::luminanceOf;

namespace
{
constexpr auto numContactPlaces = 24;

// The places wind around the pixel by this angle, ever further away.
const auto turnPerContactPlace = std::atan2(0.67549f, -0.73737f);

Float inFours(const Float& value)
{
    return value - 4.f * floor(value / 4.f);
}

// From 0 up to 1 in 16 steps.
Float turnAt(const Float2& pixel)
{
    auto column = floor(pixel.x());
    auto row = floor(pixel.y());

    return (4.f * inFours(column + 2.f * row) + inFours(row)) / 16.f;
}

Float2 turned(const Float2& direction, float angle)
{
    const auto cosine = std::cos(angle);
    const auto sine = std::sin(angle);

    return float2(direction.x() * cosine - direction.y() * sine,
                  direction.x() * sine + direction.y() * cosine);
}

// The cosine between the normal and the way there, less what a flat surface may
// show by mistake. The way to another pixel is longer than half of one.
Float heightAbove(const Float3& normal, const Float3& away, const Float& pixelSize)
{
    auto distance = max(length(away), 0.5f * pixelSize);
    return max(dot(normal, away) / distance - 0.079f, 0.f);
}

Float reachInMetres(const Float& depth)
{
    return 0.58f + min(max(depth - 14.f, 0.f) * 0.024f, 20.f);
}

Float3 lightOfSurface(const Uniform<Texture2D>& scene, const Float2& pixel)
{
    constexpr auto mostLight = 32.f;

    auto radiance = radianceFromScene(load(scene, toInt(pixel), 0).xyz());
    auto light = clamp(radiance, 0.f, mostLight);

    return light / (1.f + 0.99f * light);
}

// How far the light that comes back matters, and only by day.
Float streetShare(const Float& depth)
{
    auto beyondTheHand = smoothstep(0.95f, 2.7f, depth);
    auto beforeTheHaze = 1.f - smoothstep(170.f, 380.f, depth);

    return beyondTheHand * beforeTheHaze * ContactShade::nearShare(depth);
}

Float lostLight(const NearbySurfaces& nearby, const Float& depth)
{
    constexpr auto mostLost = 1.6f;

    auto street = streetShare(depth);
    auto strength = (1.f - smoothstep(800.f, 2000.f, depth))
                    * (1.f - 0.32f * smoothstep(22.f, 160.f, depth));
    auto lost = nearby.occlusion * (0.156f - 0.012f * street)
                + nearby.cavity * ContactShade::nearShare(depth)
                      * (0.096f + 0.092f * street);

    return min(strength * lost, mostLost);
}

Float3 returnedLight(const NearbySurfaces& nearby, const Float& depth)
{
    auto inCavity = streetShare(depth) * smoothstep(0.22f, 2.75f, nearby.cavity);
    auto tint = nearby.light / max(luminanceOf(nearby.light), 0.084f);
    auto tinted = nearby.light * mix(1.f, min(tint, 1.7f), 0.16f);

    return tinted * (0.072f - 0.019f * inCavity);
}
} // namespace

NearbySurfaces surfacesNear(const Uniform<Texture2D>& scene,
                            const SceneSurface& surface,
                            const Float2& pixel,
                            const Float3& position)
{
    auto normal = surface.facingAt(pixel, position).normal;
    auto reach = reachInMetres(-position.z());
    auto pixelSize = surface.pixelSizeAt(position);
    auto reachInPixels = clamp(reach / pixelSize, 5.f, 146.f);
    auto firstAngle = 2.f * std::numbers::pi_v<float> * turnAt(pixel);
    auto firstDirection = float2(cos(firstAngle), sin(firstAngle));

    auto surfaceAt = [&](int place)
    {
        const auto along = ((float) place + 0.5f) / (float) numContactPlaces;
        auto direction = turned(firstDirection, turnPerContactPlace * (float) place);
        auto offset = direction * (1.35f + reachInPixels * (along * along));
        auto otherPixel = pixel + floor(offset + 0.5f);
        auto seenPixel = min(max(floor(otherPixel), 0.f), surface.imageSize - 1.f);

        // The surface at the edge of the picture goes on beyond it. The one being
        // shaded may do so too, and must not shade itself.
        auto seen = surface.positionAt(seenPixel);
        auto away = surface.positionAt(otherPixel, -seen.z()) - position;
        auto standsOut = heightAbove(normal, seen - position, pixelSize) > 0.f;

        auto distance = length(away);
        auto isInReach = 1.f - smoothstep(0.13f, 1.05f, 0.58f * distance / reach);
        auto height = heightAbove(normal, away, pixelSize);
        auto covered = select(standsOut, height * isInReach, 0.f);
        auto isTouching = 1.f - smoothstep(0.015f, 0.18f, distance);

        return NearbySurfaces {covered,
                               covered * isTouching,
                               covered * lightOfSurface(scene, seenPixel)};
    };

    auto sum = surfaceAt(0);
    sum.light = surfaceAt(1).light;

    for (auto place = 1; place < numContactPlaces; ++place)
    {
        auto nearby = surfaceAt(place);
        sum.occlusion = sum.occlusion + nearby.occlusion;
        sum.cavity = sum.cavity + nearby.cavity;

        if (place > 1 && place % 3 == 1)
            sum.light = sum.light + nearby.light;
    }

    return sum;
}

ContactShader::ContactShader()
{
    compile();
}

void ContactShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, scene)
    surface.visit(visitor);
}

void ContactShader::define()
{
    auto corner = vertexInput(&EACPModels::Blocks::FullscreenCornerVertex::position);
    setPosition(float4(corner, 0.f, 1.f));

    auto pixel = fragmentCoordinate().xy();
    auto position = surface.positionAt(pixel);
    auto depth = -position.z();
    auto shade = var(float4(constant(0.f), 0.f, 0.f, 0.f));

    ifThen(depth < ContactShade::farthestShade,
           [&]
           {
               auto nearby = surfacesNear(scene, surface, pixel, position);
               shade =
                   float4(returnedLight(nearby, depth), lostLight(nearby, depth));
           });

    setFragment(shade.get());
}
} // namespace blendiny::Render
