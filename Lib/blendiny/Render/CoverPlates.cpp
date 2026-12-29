// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "CoverPlates.h"

#include "PlateCanvas.h"

#include <blendiny/Traffic/LaneRandom.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace blendiny::Render
{
namespace
{
using PlateRandom = Traffic::LaneRandom;

constexpr auto plateFormat = eacp::GPU::TextureFormat::RGBA8UnormSrgb;
constexpr auto bytesPerPlateTexel = 4;
constexpr auto platePi = std::numbers::pi;

// Moved down by `down`, to draw a relief's shadow, its light and its face.
void addSpokes(PlateCanvas& canvas, double down, double width)
{
    constexpr auto numSpokes = 20;
    constexpr auto hub = 17.0;
    constexpr auto innerRing = 53.0;
    constexpr auto lettersStart = 104.0;
    constexpr auto lettersEnd = 145.0;
    constexpr auto rim = 167.0;

    for (auto spoke = 0; spoke < numSpokes; ++spoke)
    {
        auto angle = platePi * spoke / 10.0;
        auto across = std::sin(angle);
        auto below = std::cos(angle);
        auto start = spoke % 2 == 1 ? 51.0 : hub;
        auto end = below < -0.74 ? lettersStart : rim;

        canvas.addLine({across * start, below * start + down},
                       {across * end, below * end + down},
                       width);
    }

    for (auto radius: {hub, innerRing, lettersStart})
        canvas.addRing({0.0, down}, radius, width);

    canvas.addOpenRing({0.0, down}, lettersEnd, width, 0.227 * platePi);

    constexpr auto letters = std::string_view {"CECo"};
    constexpr auto typeSize = 31.0;
    constexpr auto turnPerLetter = 0.281;

    constexpr auto fromMiddle = 135.0;
    constexpr auto middleLetter = 1.5;

    for (auto index = 0; index < (int) letters.size(); ++index)
    {
        auto turn = (index - middleLetter) * turnPerLetter;
        auto downBeforeTurn =
            PlatePoint {down * std::sin(turn), down * std::cos(turn)};

        canvas.addLetter(letters[(std::size_t) index],
                         {downBeforeTurn.x, downBeforeTurn.y - fromMiddle},
                         typeSize,
                         turn);
    }
}

void addCrossHatch(PlateCanvas& canvas,
                   std::string_view label,
                   double down,
                   double width)
{
    constexpr auto pitch = 25.8;
    constexpr auto reach = 6;
    constexpr auto reachInPitches = 5.89;
    constexpr auto halfLength = 7.0;
    constexpr auto halfGap = 6.0;

    for (auto column = -reach; column <= reach; ++column)
        for (auto row = -reach; row <= reach; ++row)
        {
            auto isUnderLetters = row == 0;

            if (isUnderLetters
                || column * column + row * row > reachInPitches * reachInPitches)
                continue;

            auto x = column * pitch;
            auto y = row * pitch + down;
            auto isLevel = (column + row) % 2 != 0;

            for (auto side: {-halfGap, halfGap})
            {
                if (isLevel)
                    canvas.addLine({x - halfLength, y + side},
                                   {x + halfLength, y + side},
                                   width);
                else
                    canvas.addLine({x + side, y - halfLength},
                                   {x + side, y + halfLength},
                                   width);
            }
        }

    constexpr auto typeSize = 28.0;
    canvas.addWord(label, {0.0, 1.0 + down}, typeSize);
}

void paintRim(PlateCanvas& canvas)
{
    canvas.addBox({-coverPlateSize / 2.0, -coverPlateSize / 2.0},
                  coverPlateSize,
                  coverPlateSize);
    canvas.paint(0x423d38);
    canvas.addRing({}, 187.0, 8.0);
    canvas.paint(0x736152);
    canvas.addRing({}, 184.0, 2.0);
    canvas.paint(0xa18e7c);
    canvas.addRing({}, 179.0, 8.0);
    canvas.paint(0x211f1d);
    canvas.addDisc({}, 175.0);
    canvas.paint(0x675e58);
    canvas.addRing({}, 171.0, 3.0);
    canvas.paint(0x9b8a76);
}

void paintRustBlotches(PlateCanvas& canvas, PlateRandom& random)
{
    constexpr auto numBlotches = 108;

    for (auto blotch = 0; blotch < numBlotches; ++blotch)
    {
        auto angle = random.next() * platePi * 2.0;
        auto fromMiddle = 161.0 * std::sqrt(random.next());
        auto radius = 6.0 + random.next() * 40.0;
        auto isRust = random.next() < 0.39;

        canvas.addDisc({fromMiddle * std::sin(angle), fromMiddle * std::cos(angle)},
                       radius);

        if (isRust)
            canvas.paint(0x8a3722, 0x2e);
        else
            canvas.paint(0x130f0d, 0x19);
    }
}

void paintPattern(PlateCanvas& canvas, CoverPlate plate)
{
    struct Pass
    {
        double down = 0.0;
        double width = 0.0;
        int rgb = 0;
    };

    constexpr auto shadowLightAndFace = std::array {Pass {2.0, 7.0, 0x1d1916},
                                                    Pass {-1.0, 5.0, 0xaa9c8c},
                                                    Pass {0.5, 4.0, 0x87796a}};

    for (auto& pass: shadowLightAndFace)
    {
        if (plate == CoverPlate::Electric)
            addSpokes(canvas, pass.down, pass.width);
        else
            addCrossHatch(canvas,
                          plate == CoverPlate::Sewer ? "N.Y.C.  SEWER"
                                                     : "N.Y.C.  WATER",
                          pass.down,
                          pass.width);

        canvas.paint(pass.rgb);
    }
}

void paintPickHoles(PlateCanvas& canvas)
{
    for (auto x: {-150.0, 150.0})
    {
        canvas.addDisc({x, 2.0}, 10.0);
        canvas.paint(0x917c68);
        canvas.addDisc({x, 0.0}, 8.0);
        canvas.paint(0x15130f);
    }
}

void paintSpecks(PlateCanvas& canvas, PlateRandom& random)
{
    constexpr auto numSpecks = 9900;
    constexpr auto speckSize = 1.5;

    for (auto speck = 0; speck < numSpecks; ++speck)
    {
        auto isDark = random.next() < 0.5;
        auto x = (random.next() - 0.5) * coverPlateSize;
        auto y = (random.next() - 0.5) * coverPlateSize;
        canvas.addBox({x, y}, speckSize, speckSize);

        if (isDark)
            canvas.paint(0x160c09, 0x44);
        else
            canvas.paint(0xe6bb93, 0x39);
    }
}

// The original first fills the noise of its streets from the same sequence.
PlateRandom randomAfterStreetNoise()
{
    constexpr auto numNoiseBytes = 256 * 256 * 4;
    auto random = PlateRandom::withSeed(721858u);

    for (auto index = 0; index < numNoiseBytes; ++index)
        random.next();

    return random;
}
} // namespace

eacp::Vector<std::uint8_t> coverPlateBytes()
{
    constexpr auto texelsPerRow = numCoverPlates * coverPlateSize;
    auto bytes = eacp::Vector<std::uint8_t>(texelsPerRow * coverPlateSize
                                            * bytesPerPlateTexel);
    auto random = randomAfterStreetNoise();

    for (auto plate: {CoverPlate::Sewer, CoverPlate::Water, CoverPlate::Electric})
    {
        auto canvas = PlateCanvas {coverPlateSize};
        paintRim(canvas);
        paintRustBlotches(canvas, random);
        paintPattern(canvas, plate);

        if (plate != CoverPlate::Electric)
            paintPickHoles(canvas);

        paintSpecks(canvas, random);

        for (auto row = 0; row < coverPlateSize; ++row)
            for (auto column = 0; column < coverPlateSize; ++column)
            {
                auto texel =
                    row * texelsPerRow + (int) plate * coverPlateSize + column;
                auto* target = &bytes[texel * bytesPerPlateTexel];
                std::ranges::copy(canvas.colourAt(column, row), target);
                target[3] = (std::uint8_t) PlateCanvas::opaque;
            }
    }

    return bytes;
}

eacp::GPU::MipChain coverPlateLevels()
{
    auto bytes = coverPlateBytes();
    return eacp::GPU::buildMipChain(
        bytes.data(), numCoverPlates * coverPlateSize, coverPlateSize, plateFormat);
}

namespace
{
eacp::GPU::Texture uploadedPlates(const eacp::GPU::MipChain& chain)
{
    const auto descriptor =
        eacp::GPU::TextureDescriptor {.width = numCoverPlates * coverPlateSize,
                                      .height = coverPlateSize,
                                      .format = plateFormat,
                                      .mipLevels = chain.levelCount()};

    auto levels = eacp::Vector<eacp::GPU::TextureSubresource> {};

    for (auto level = 0; level < chain.levelCount(); ++level)
        levels.add({.level = level, .pixels = chain.level(level)});

    return eacp::GPU::Device::shared().makeTextureFromSubresources(descriptor,
                                                                   levels);
}

eacp::GPU::Sampler plateSampler()
{
    auto descriptor = eacp::GPU::SamplerDescriptor {};
    descriptor.minFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.magFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.mipFilter = eacp::GPU::SamplerMipFilter::Linear;
    descriptor.maxAnisotropy = 4;

    return eacp::GPU::Device::shared().makeSampler(descriptor);
}
} // namespace

CoverPlateTexture::CoverPlateTexture(const eacp::GPU::MipChain& levels)
    : atlas(uploadedPlates(levels))
    , sampler(plateSampler())
{
}
} // namespace blendiny::Render
