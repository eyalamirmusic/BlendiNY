// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "CobblesReference.h"

#include <blendiny/Render/GroundNoise.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace RenderTests
{
using blendiny::Render::Vec3;

namespace CobblesReference
{
using Texel = std::array<float, 4>;
using Bytes = std::span<const std::uint8_t>;

constexpr auto roadHalfWidth = 4.35f;

float smoothRamp(float from, float to, float value)
{
    auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

float fractionOf(float value)
{
    return value - std::floor(value);
}

float blend(float from, float to, float share)
{
    return from + (to - from) * share;
}

float decoded(std::uint8_t byte, bool isSrgb)
{
    auto value = (float) byte / 255.f;

    if (!isSrgb)
        return value;

    return value <= 0.04045f ? value / 12.92f
                             : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

// Bilinear and repeating, at a place in texels.
Texel texelAt(Bytes bytes, int size, float x, float y, bool isSrgb = false)
{
    auto left = std::floor(x - 0.5f);
    auto top = std::floor(y - 0.5f);
    auto shareX = x - 0.5f - left;
    auto shareY = y - 0.5f - top;

    auto wrapped = [&](float index) { return ((int) index % size + size) % size; };

    auto at = [&](float column, float row, int channel)
    {
        auto index = (wrapped(row) * size + wrapped(column)) * 4 + channel;
        return decoded(bytes[(std::size_t) index], isSrgb && channel < 3);
    };

    auto result = Texel {};

    for (auto channel = 0; channel < 4; ++channel)
        result[(std::size_t) channel] = blend(
            blend(at(left, top, channel), at(left + 1.f, top, channel), shareX),
            blend(at(left, top + 1.f, channel),
                  at(left + 1.f, top + 1.f, channel),
                  shareX),
            shareY);

    return result;
}

Texel noiseAt(float x, float y)
{
    static const auto bytes = blendiny::Render::groundNoiseBytes(721858);
    return texelAt({bytes.data(), (std::size_t) bytes.size()}, 256, x, y);
}

Texel scanAt(const eacp::GPU::MipChain& chain, float u, float v, bool isSrgb)
{
    constexpr auto size = blendiny::Render::groundScanSize;
    auto& level = chain.levels[0];
    return texelAt({level.data(), (std::size_t) level.size()},
                   size,
                   fractionOf(u) * size,
                   fractionOf(v) * size,
                   isSrgb);
}
float distanceToCut(float x, float y)
{
    constexpr auto length = 145.f;
    y -= length * std::floor(y / length);

    auto boxAt = [&](float middleX, float middleY, float halfX, float halfY)
    {
        return std::max(std::abs(x - middleX) - halfX,
                        std::abs(y - middleY) - halfY);
    };

    return std::min({boxAt(.45f, 39.1f, 1.36f, .54f),
                     boxAt(-1.50f, 110.6f, .23f, 5.28f),
                     boxAt(2.08f, 62.2f, .46f, 1.63f),
                     boxAt(-.47f, 86.94f, .612f, .62f),
                     boxAt(1.255f, 76.44f, .55f, .59f),
                     boxAt(1.27f, 77.29f, .167f, .83f)});
}

struct Surface
{
    Vec3 colour;
    float asphaltShare = 0.f;
};

Surface
    surfaceAt(const blendiny::Render::GroundTextureLevels& scans, float x, float z)
{
    auto y = -z;
    auto region = noiseAt(x * .8f, y * .28f);
    auto block = noiseAt(x * 2.f, y * 1.12f);
    auto grain = noiseAt(x * 36.f, y * 36.f);
    auto fines = noiseAt(x * 131.f, y * 131.f);

    auto curb = roadHalfWidth - std::abs(x);
    auto warpX = .052f * (block[2] - .5f) + .238f * (region[0] - .5f)
                 + .0037f * (grain[0] - .5f);
    auto warpY = .021f * (block[3] - .5f) + .123f * (region[1] - .5f)
                 + .0037f * (grain[1] - .5f);
    auto verge = curb + .027f * (block[0] - .5f) + .008f * (grain[2] - .5f);
    auto isAlongKerb = verge <= .286f;

    auto u = (isAlongKerb ? y + warpX : x + warpX) * .244f;
    auto v = (isAlongKerb ? verge + .078f : y + warpY) * .596f;

    auto row = v * 12.f + .5f + .049f * (grain[0] - .5f) + .028f * (grain[1] - .5f);
    auto index = std::floor(row);
    auto stretch = .846f + .294f * fractionOf(index * .71821f);
    u = u * stretch + fractionOf(index * .32459f)
        + .042f * (index - 2.f * std::floor(index / 2.f));

    auto split = 1.f - smoothRamp(0.f, .018f, std::abs(verge - .286f));
    auto joint =
        std::max(smoothRamp(.437f, .498f, std::abs(fractionOf(row) - .5f)), split);

    auto bas = scanAt(scans.srgbCobbles, u, v, true);
    auto arm = scanAt(scans.cobbleProfile, u, v, false);

    auto warm = std::clamp(
        .48f + 3.1f * (bas[0] - bas[2]) + .27f * (block[0] - .5f), .04f, .93f);
    auto grey = bas[0] * .34f + bas[1] * .48f + bas[2] * .18f;
    auto relief = smoothRamp(-.29f, .955f, arm[0]) * (.725f + .3f * arm[2]);
    auto patina = .73f + .25f * region[2] + .15f * block[1];
    auto oil = std::clamp(1.3f - std::abs(curb - 1.f) * .89f, 0.f, 1.f)
               * smoothRamp(.46f, .88f, .45f * block[0] + .55f * region[2]);
    auto dirt = std::exp(-std::max(curb, 0.f) * 4.1f) * (.4f + .85f * block[3]);

    auto scratch = scanAt(scans.srgbSlab, x * .52f, y * .52f, true)[0];
    auto tarBase = .62f * region[3] + .27f * block[1] + .12f * grain[0]
                   + .11f * (scratch - .26f);
    auto work = std::max(std::max(0.f, .138f - .115f * std::abs(x + 1.58f)),
                         .24f * (1.f - smoothRamp(0.f, .27f, curb)));

    // The road ends 3.3 m beyond both ends of the block.
    auto endD = std::min(y + 3.3f, 148.3f - y);
    auto cut =
        std::min(distanceToCut(x, y),
                 endD - .41f + .15f * (block[2] - .5f) + .032f * (grain[3] - .5f));
    auto infill = smoothRamp(.786f, .882f, tarBase + work + .21f * (.6f - arm[2]));
    infill = std::max(
        infill,
        1.f
            - smoothRamp(-.032f,
                         .023f,
                         cut + .071f * (grain[3] - .5f) + .092f * (block[1] - .5f)));
    auto pitchShade =
        .19f + scratch * 1.35f + grain[0] * .25f + fines[0] * .47f + block[1] * .20f;
    auto pitchChips = .11f * smoothRamp(.82f, .99f, fines[2]);

    constexpr auto pitchTint = std::array {.073f, .071f, .068f};
    constexpr auto pitchDust = std::array {.014f, .012f, .01f};
    constexpr auto cool = std::array {.655f, .765f, .882f};
    constexpr auto warmTint = std::array {.852f, .793f, .777f};
    constexpr auto bedding = std::array {.057f, .049f, .042f};
    constexpr auto dust = std::array {1.f, .806f, .593f};

    auto channelOf = [&](std::size_t channel)
    {
        auto stone = blend(bas[channel], grey, .57f)
                     * blend(cool[channel], warmTint[channel], warm) * relief;
        auto granite =
            blend(stone, bedding[channel] * (.71f + .57f * grain[1]), .813f * joint);
        auto pitch =
            (pitchTint[channel] * pitchShade + pitchChips) * (.82f + .23f * arm[0])
            + pitchDust[channel] * region[1];
        auto ground = blend(granite, pitch, infill);

        ground *= patina * (1.f - .53f * oil);
        ground *= 1.f - .26f * (1.f - smoothRamp(0.f, .07f, std::abs(cut)));
        ground *= blend(.42f, 1.f, smoothRamp(0.f, .37f, curb));
        ground += dust[channel]
                  * (.18f * smoothRamp(.56f, .88f, grain[2])
                     + .24f * smoothRamp(.72f, .92f, fines[1]))
                  * dirt;
        ground *= 1.f - .457f * dirt * smoothRamp(.52f, .84f, grain[0]);
        return ground * (1.f + .23f * (fines[0] - .5f));
    };

    return {{channelOf(0), channelOf(1), channelOf(2)}, infill};
}
} // namespace CobblesReference

Vec3 expectedCobbles(const blendiny::Render::GroundTextureLevels& scans,
                     float x,
                     float z)
{
    return CobblesReference::surfaceAt(scans, x, z).colour;
}

float expectedAsphaltShare(const blendiny::Render::GroundTextureLevels& scans,
                           float x,
                           float z)
{
    return CobblesReference::surfaceAt(scans, x, z).asphaltShare;
}
} // namespace RenderTests
