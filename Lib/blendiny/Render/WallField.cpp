// The weathering is ported from city/walls.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "WallField.h"

#include <blendiny/Traffic/LaneRandom.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
namespace
{
using FieldRandom = Traffic::LaneRandom;

constexpr auto numFieldTexels = wallFieldSize * wallFieldSize;
constexpr auto numFieldChannels = 4;

enum FieldChannel
{
    FieldTone,
    FieldMortar,
    FieldCoarse,
    FieldFine
};

struct FieldOctave
{
    int cells = 0;
    double weight = 0.0;
};

struct FieldStep
{
    int cell = 0;
    int nextCell = 0;
    double share = 0.0;
};

eacp::Vector<float> randomFieldValues(FieldRandom& random, int count)
{
    auto values = eacp::Vector<float> {};
    values.resize(count);

    for (auto& value: values)
        value = (float) (random.next() - 0.5);

    return values;
}

eacp::Vector<FieldStep> fieldStepsAcross(int cells)
{
    auto steps = eacp::Vector<FieldStep> {};
    steps.resize(wallFieldSize);

    for (auto texel = 0; texel < wallFieldSize; ++texel)
    {
        auto cell = texel * cells / wallFieldSize;
        auto part = (double) (texel * cells % wallFieldSize) / wallFieldSize;
        steps[texel] = {cell, (cell + 1) % cells, part * part * (3.0 - 2.0 * part)};
    }

    return steps;
}

void addFieldOctave(eacp::Vector<float>& noise,
                    FieldRandom& random,
                    const FieldOctave& octave)
{
    auto lattice = randomFieldValues(random, octave.cells * octave.cells);
    auto steps = fieldStepsAcross(octave.cells);

    auto valueAlong = [&](int latticeRow, const FieldStep& step) -> double
    {
        auto first = latticeRow * octave.cells;
        return (1.0 - step.share) * lattice[first + step.cell]
               + step.share * lattice[first + step.nextCell];
    };

    for (auto y = 0; y < wallFieldSize; ++y)
    {
        const auto& up = steps[y];

        for (auto x = 0; x < wallFieldSize; ++x)
        {
            const auto& along = steps[x];
            auto value = (1.0 - up.share) * valueAlong(up.cell, along)
                         + up.share * valueAlong(up.nextCell, along);

            auto& texel = noise[y * wallFieldSize + x];
            texel = (float) (texel + octave.weight * value);
        }
    }
}

eacp::Vector<float> fieldNoise(FieldRandom& random,
                               std::initializer_list<FieldOctave> octaves)
{
    auto noise = eacp::Vector<float> {};
    noise.resize(numFieldTexels);

    for (const auto& octave: octaves)
        addFieldOctave(noise, random, octave);

    return noise;
}

// Truncates, as the original's byte array does.
std::uint8_t fieldByte(double value)
{
    return (std::uint8_t) std::clamp(value, 0.0, 255.0);
}

void writeFieldNoise(eacp::Vector<std::uint8_t>& bytes,
                     const eacp::Vector<float>& noise,
                     FieldChannel channel)
{
    for (auto texel = 0; texel < numFieldTexels; ++texel)
        bytes[numFieldChannels * texel + channel] =
            fieldByte(128.0 + noise[texel] * 255.0);
}

void writeFieldBricks(eacp::Vector<std::uint8_t>& bytes,
                      const eacp::Vector<float>& noise,
                      const eacp::Vector<float>& brickTones)
{
    constexpr auto brickWidth = 0.206;
    constexpr auto brickHeight = 0.068;

    for (auto y = 0; y < wallFieldSize; ++y)
        for (auto x = 0; x < wallFieldSize; ++x)
        {
            auto texel = y * wallFieldSize + x;
            auto rough = (double) noise[texel];

            auto up = (y + 0.5) / wallFieldSize * wallFieldCourses + 0.038 * rough;
            auto course = (int) std::floor(up);
            auto stagger = (course % 2) * 0.5;

            auto along = (x + 0.5) / wallFieldSize * wallFieldBricks + stagger
                         + 0.011 * rough;
            auto brick = (int) std::floor(along);

            auto tone =
                brickTones[course * wallFieldBricks + brick % wallFieldBricks];
            auto toSide = (0.5 - std::abs(along - brick - 0.5)) * brickWidth;
            auto toBed = (0.5 - std::abs(up - course - 0.5)) * brickHeight;
            auto toJoint = std::min(toSide, toBed);
            auto mortar = 1.04 - toJoint * 87.0 + rough * 0.19;

            auto* channels = &bytes[numFieldChannels * texel];
            channels[FieldTone] = fieldByte(127.0 + tone * 199.0 + rough * 51.0);
            channels[FieldMortar] = fieldByte(255.0 * mortar);
        }
}
} // namespace

eacp::Vector<std::uint8_t> wallFieldBytes()
{
    auto random = FieldRandom::withSeed(778644u);
    auto bytes = eacp::Vector<std::uint8_t> {};
    bytes.resize(numFieldTexels * numFieldChannels);

    auto coarse = fieldNoise(random, {{4, 1.22}, {8, 0.58}, {16, 0.27}, {32, 0.18}});
    writeFieldNoise(bytes, coarse, FieldCoarse);

    auto fine = fieldNoise(
        random, {{32, 0.8}, {64, 0.53}, {128, 0.41}, {wallFieldSize, 0.45}});
    writeFieldNoise(bytes, fine, FieldFine);

    auto brickTones = randomFieldValues(random, wallFieldBricks * wallFieldCourses);
    writeFieldBricks(bytes, fine, brickTones);
    return bytes;
}

eacp::GPU::Texture makeWallField()
{
    auto descriptor = eacp::GPU::TextureDescriptor {};
    descriptor.width = wallFieldSize;
    descriptor.height = wallFieldSize;
    descriptor.mipmapped = true;

    auto bytes = wallFieldBytes();
    return eacp::GPU::Device::shared().makeTexture(descriptor, bytes.data());
}

eacp::GPU::Sampler makeWallFieldSampler()
{
    auto descriptor = eacp::GPU::SamplerDescriptor {};
    descriptor.addressU = eacp::GPU::SamplerAddressMode::Repeat;
    descriptor.addressV = eacp::GPU::SamplerAddressMode::Repeat;
    descriptor.minFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.magFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.mipFilter = eacp::GPU::SamplerMipFilter::Linear;
    descriptor.maxAnisotropy = 4;

    return eacp::GPU::Device::shared().makeSampler(descriptor);
}
} // namespace blendiny::Render
