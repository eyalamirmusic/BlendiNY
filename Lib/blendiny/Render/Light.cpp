#include "Light.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
namespace
{
float smoothstep(float from, float to, float value)
{
    const auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// 1 well inside Central Park, 0 outside it.
float centralParkShare(const Vec3& eye)
{
    const auto fromCentreX = eye.x + 1034.4f;
    const auto fromCentreZ = eye.z + 7208.6f;
    const auto across = std::abs(0.998f * fromCentreX - 0.063f * fromCentreZ);
    const auto along = std::abs(0.063f * fromCentreX + 0.998f * fromCentreZ);

    return (1.f - smoothstep(260.f, 480.f, across))
           * (1.f - smoothstep(1815.f, 2115.f, along));
}

float fogDensityAt(const Vec3& eye, float height, float aloft)
{
    const auto streetHaze = 0.00035f - 0.000412f * centralParkShare(eye);
    const auto overLand =
        0.000225f + streetHaze * std::exp(-std::max(0.f, height - 6.f) / 90.f);
    const auto overHarbour = 0.000068f + 0.000092f * smoothstep(10.f, 388.f, height);
    const auto harbourShare = smoothstep(2390.f, 3270.f, eye.z);

    return std::lerp(overLand, overHarbour, harbourShare) * (0.94f - 0.146f * aloft);
}

float horizonFadeStartIn(float fogDensity)
{
    constexpr auto clearestDensity = 0.00009f;
    constexpr auto haziestDensity = 0.00025f;
    constexpr auto startInHaze = 3180.f;
    constexpr auto startInClearAir = 4500.f;

    return std::lerp(startInClearAir,
                     startInHaze,
                     smoothstep(clearestDensity, haziestDensity, fogDensity));
}
} // namespace

Light lightAt(const Vec3& eye, float heightAboveGround)
{
    const auto aloft = smoothstep(28.f, 245.f, heightAboveGround);
    const auto fogDensity = fogDensityAt(eye, heightAboveGround, aloft);

    return {
        .eye = eye,
        .aloft = aloft,
        .towardsSun = normalize(Vec3 {-0.395f, 1.18f, 0.84f}),
        .sunColour = {1.f, 0.864f, 0.716f},
        .sunIntensity = 4.39f,
        .skyColour = {0.5351f, 0.7107f, 0.9882f},
        .groundColour = {0.7655f, 0.5881f, 0.4269f},
        .hemisphereIntensity = 1.184f * (1.f - 0.169f * aloft),
        .horizon = Vec3 {0.2560f, 0.2958f, 0.3373f} * (1.f - 0.063f * aloft),
        .zenith = {0.0360f, 0.0887f, 0.2132f},
        .horizonHalvings = 5.74f + 0.61f * aloft,
        .fogColour = Vec3 {0.1688f, 0.2055f, 0.2518f} * (1.f - 0.135f * aloft),
        .fogDensity = fogDensity,
        .horizonFadeStart = horizonFadeStartIn(fogDensity),
        .horizonFadeEnd = 6440.f,
    };
}
} // namespace blendiny::Render
