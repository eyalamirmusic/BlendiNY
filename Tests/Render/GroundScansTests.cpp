#include "FloatView.h"
#include "Offscreen.h"

#include <blendiny/Render/GroundNoise.h>
#include <blendiny/Render/GroundPatterns.h>
#include <blendiny/Render/MeshShader.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace GroundScansTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto numTexels = 512;

const GroundTextureLevels& scans()
{
    static const auto levels = GroundTextureLevels::embedded();
    return levels;
}

// A cover with the average colour that the original gives it, in linear light.
struct ScannedCover
{
    GroundCover cover;
    Vec3 average;
};

constexpr auto scannedCovers =
    std::array {ScannedCover {GroundCover::Asphalt, {0.095f, 0.094f, 0.091f}},
                ScannedCover {GroundCover::Flags, {0.216f, 0.202f, 0.187f}},
                ScannedCover {GroundCover::Land, {0.124f, 0.118f, 0.112f}},
                ScannedCover {GroundCover::Curb, {0.173f, 0.166f, 0.161f}},
                ScannedCover {GroundCover::Park, {0.087f, 0.147f, 0.038f}},
                ScannedCover {GroundCover::Turf, {0.035f, 0.111f, 0.049f}}};

struct GroundScansShader final : EACPModels::Blocks::ComposedProgram
{
    GroundScansShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(
            visitor, start, stepRight, stepDown, albedo, unitNormal, cover)
        ground.visit(visitor);
        ground.visitWithoutSamplers(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto pixel = fragmentCoordinate().xy() - 0.5f;
        auto fromStart = stepRight * pixel.x() + stepDown * pixel.y();
        auto bare = GroundFinish {albedo, unitNormal, cover * 0.f, cover * 0.f};
        auto finish = ground.laidOver(*this,
                                      bare,
                                      cover / 255.f,
                                      start + fromStart,
                                      fromStart,
                                      start.xy() * 0.f);

        setFragment(float4(finish.albedo, finish.unitNormal.y()));
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> start;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepRight;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepDown;
    eacp::GPU::Uniform<eacp::GPU::Float3> albedo;
    eacp::GPU::Uniform<eacp::GPU::Float3> unitNormal;
    eacp::GPU::Uniform<eacp::GPU::Float> cover;
    GroundPatterns ground;
};

struct GroundScansView
{
    explicit GroundScansView(bool showsScans = true)
    {
        if (showsScans)
            view.shader.ground.show(textures);
    }

    // Square pixels, side by side towards the east.
    eacp::Vector<FloatTexel>
        eastwards(const ScannedCover& ground, const Vec3& start, float pixel)
    {
        view.shader.start = start;
        view.shader.stepRight = Vec3 {pixel, 0.f, 0.f};
        view.shader.stepDown = Vec3 {0.f, 0.f, pixel};
        view.shader.albedo = ground.average;
        view.shader.unitNormal = upwards;
        view.shader.cover = (float) ground.cover;
        return view.texels();
    }

    // Side by side down the face of a kerb that looks south.
    eacp::Vector<FloatTexel> downKerbFace(const Vec3& start, float pixel)
    {
        view.shader.start = start;
        view.shader.stepRight = Vec3 {0.f, -pixel, 0.f};
        view.shader.stepDown = Vec3 {pixel, 0.f, 0.f};
        view.shader.albedo = Vec3 {0.173f, 0.166f, 0.161f};
        view.shader.unitNormal = south;
        view.shader.cover = (float) GroundCover::Curb;
        return view.texels();
    }

    GroundTextures textures {scans()};
    FloatView<GroundScansShader> view {numTexels};
};

struct GridPlace
{
    float x = 0.f;
    float y = 0.f;
};

GridPlace gridAt(float x, float z)
{
    return {0.998027f * x - 0.062791f * z, 0.062791f * x + 0.998027f * z};
}

// Of the nearest texel, which is as fine as the pixels of these tests.
float greenOf(const eacp::GPU::MipChain& chain, float u, float v)
{
    auto texelAlong = [](float coordinate)
    {
        auto within = coordinate - std::floor(coordinate);
        return std::min((int) (within * groundScanSize), groundScanSize - 1);
    };

    auto index = (texelAlong(v) * groundScanSize + texelAlong(u)) * 4 + 1;
    return std::pow((float) chain.levels[0][index] / 255.f, 2.2f);
}

GridPlace shiftOfFlagAt(const GridPlace& place)
{
    static const auto noise = groundNoiseBytes();
    auto wrapped = [](float metres)
    { return (int) std::floor(metres / 1.524f) & (groundNoiseSize - 1); };

    auto index = (wrapped(place.y) * groundNoiseSize + wrapped(place.x)) * 4;
    return {(float) noise[index + 2] / 255.f, (float) noise[index] / 255.f};
}

float expectedGreen(GroundCover cover, const GridPlace& place, float zoom)
{
    auto& levels = scans();
    auto at = [&](const eacp::GPU::MipChain& chain,
                  float scansPerMetre,
                  const GridPlace& shift = {})
    {
        auto scale = scansPerMetre * zoom;
        return greenOf(chain, place.x * scale + shift.x, place.y * scale + shift.y);
    };

    switch (cover)
    {
        case GroundCover::Asphalt:
            return at(levels.srgbAsphalt, 0.314f);
        case GroundCover::Flags:
            return at(levels.srgbSlab, 0.47f, shiftOfFlagAt(place));
        case GroundCover::Land:
            return at(levels.srgbSlab, 0.408f);
        case GroundCover::Park:
        case GroundCover::Turf:
            return at(levels.srgbGrass, 0.396f);
        default:
            return at(levels.srgbSlab, 0.83f);
    }
}

struct Correlation
{
    void add(double x, double y)
    {
        ++count;
        sumX += x;
        sumY += y;
        sumXX += x * x;
        sumYY += y * y;
        sumXY += x * y;
    }

    double value() const
    {
        auto covariance = sumXY / count - sumX * sumY / (count * count);
        auto varianceX = sumXX / count - sumX * sumX / (count * count);
        auto varianceY = sumYY / count - sumY * sumY / (count * count);
        return covariance / std::sqrt(varianceX * varianceY);
    }

    double count = 0.0;
    double sumX = 0.0;
    double sumY = 0.0;
    double sumXX = 0.0;
    double sumYY = 0.0;
    double sumXY = 0.0;
};

double likenessTo(GroundScansView& view, const ScannedCover& ground, float zoom)
{
    constexpr auto pixel = 0.002f;
    auto sum = 0.0;
    auto numLines = 0;

    for (auto x: {-31.f, 4.f, 17.f})
        for (auto z: {-52.3f, -7.1f, 23.9f, 61.4f})
        {
            auto texels = view.eastwards(ground, {x, 0.f, z}, pixel);
            auto likeness = Correlation {};

            for (auto index = 0; index < numTexels; ++index)
            {
                auto place = gridAt(x + pixel * (float) index, z);
                likeness.add(texels[index].colour.y,
                             expectedGreen(ground.cover, place, zoom));
            }

            sum += likeness.value();
            ++numLines;
        }

    return sum / numLines;
}

double spreadOf(const eacp::Vector<FloatTexel>& texels)
{
    auto sum = 0.0;
    auto sumOfSquares = 0.0;

    for (auto& texel: texels)
    {
        sum += texel.colour.y;
        sumOfSquares += texel.colour.y * texel.colour.y;
    }

    auto mean = sum / numTexels;
    return std::sqrt(std::max(sumOfSquares / numTexels - mean * mean, 0.0)) / mean;
}

using Channels = std::array<float, 4>;

float blend(float from, float to, float share)
{
    return from + (to - from) * share;
}

float linearFromByte(std::uint8_t byte)
{
    auto encoded = (float) byte / 255.f;
    return encoded <= 0.04045f ? encoded / 12.92f
                               : std::pow((encoded + 0.055f) / 1.055f, 2.4f);
}

float numberFromByte(std::uint8_t byte)
{
    return (float) byte / 255.f;
}

// Bilinear and repeating, at a place in texels.
Channels texelsAround(const eacp::Vector<std::uint8_t>& bytes,
                      int size,
                      const GridPlace& place,
                      float (*decode)(std::uint8_t) = numberFromByte)
{
    auto left = std::floor(place.x - 0.5f);
    auto bottom = std::floor(place.y - 0.5f);
    auto shareX = place.x - 0.5f - left;
    auto shareY = place.y - 0.5f - bottom;
    auto result = Channels {};

    for (auto channel = 0; channel < 4; ++channel)
    {
        auto at = [&](int stepX, int stepY)
        {
            auto column = ((int) left + stepX) & (size - 1);
            auto row = ((int) bottom + stepY) & (size - 1);
            return decode(bytes[(row * size + column) * 4 + channel]);
        };

        result[channel] = blend(blend(at(0, 0), at(1, 0), shareX),
                                blend(at(0, 1), at(1, 1), shareX),
                                shareY);
    }

    return result;
}

Channels noiseAt(const GridPlace& place, float texelsPerMetre, float offset = 0.f)
{
    static const auto noise = groundNoiseBytes();
    return texelsAround(
        noise,
        groundNoiseSize,
        {place.x * texelsPerMetre + offset, place.y * texelsPerMetre + offset});
}

// The formulas of city/pavement.js, up close: colour, and in alpha the height of the
// normal.
FloatTexel originalGrass(GroundCover cover, const GridPlace& place)
{
    constexpr auto turfTint = std::array {0.48f, 0.82f, 1.33f};
    constexpr auto turfGreen = std::array {0.026f, 0.101f, 0.048f};
    constexpr auto coolHue = std::array {0.465f, 1.20f, 0.76f};
    constexpr auto warmHue = std::array {0.894f, 1.12f, 0.73f};

    auto large = noiseAt(place, 0.119f);
    auto wear = noiseAt(place, 0.578f, 13.f);
    auto grain = noiseAt(place, 2.17f);
    auto chips = noiseAt(place, 27.f);
    auto grit = noiseAt(place, 131.f);

    auto scale = 0.396f * groundScanSize;
    auto mirroredScale = 0.313f * groundScanSize;
    auto normalScale = 0.396f * grassNormalsSize;
    auto& levels = scans();
    auto lawn = texelsAround(levels.srgbGrass.levels[0],
                             groundScanSize,
                             {place.x * scale, place.y * scale},
                             linearFromByte);
    auto thatch = texelsAround(levels.srgbGrass.levels[0],
                               groundScanSize,
                               {place.y * mirroredScale, place.x * mirroredScale},
                               linearFromByte);
    auto normal = texelsAround(levels.grassNormals.levels[0],
                               grassNormalsSize,
                               {place.x * normalScale, place.y * normalScale});

    auto ramp = std::clamp((large[2] - 0.51f) / 0.42f, 0.f, 1.f);
    auto warmth = ramp * ramp * (3.f - 2.f * ramp);
    auto shade = 0.81f + 0.22f * large[3] + 0.11f * wear[1] + 0.121f * grain[0];
    auto colour = std::array<float, 3> {};

    for (auto channel = 0; channel < 3; ++channel)
    {
        auto natural =
            blend(lawn[channel], thatch[channel], 0.12f + 0.42f * wear[3]);
        auto park =
            natural * blend(coolHue[channel], warmHue[channel], warmth) * shade;
        colour[channel] =
            cover == GroundCover::Turf
                ? blend(park * turfTint[channel], turfGreen[channel], 0.46f)
                : park;
    }

    auto tiltX = 0.63f * (2.f * normal[0] - 1.f) + 0.17f * (chips[0] - 0.5f)
                 + 0.128f * (grit[2] - 0.5f) + 0.063f * (chips[1] - 0.5f)
                 + 0.036f * (grain[0] - 0.5f);
    auto tiltY = 0.63f * (2.f * normal[1] - 1.f) + 0.17f * (chips[2] - 0.5f)
                 + 0.128f * (grit[3] - 0.5f) + 0.063f * (chips[3] - 0.5f)
                 + 0.036f * (grain[1] - 0.5f);

    return {{colour[0], colour[1], colour[2]},
            1.f / std::sqrt(1.f + tiltX * tiltX + tiltY * tiltY)};
}
} // namespace

auto tScansGrass = test("GroundScans/grassFollowsTheOriginalsFormula") =
    whereThereIsAGpu(
        []
        {
            constexpr auto pixel = 0.001f;
            auto view = GroundScansView {};

            auto isNear = [](float actual, float expected)
            { return std::abs(actual - expected) < 0.04f * expected + 0.002f; };

            for (auto& ground: scannedCovers)
            {
                if (ground.cover != GroundCover::Park
                    && ground.cover != GroundCover::Turf)
                    continue;

                for (auto z: {-52.3f, -7.1f, 23.9f, 61.4f})
                {
                    auto texels = view.eastwards(ground, {4.f, 0.f, z}, pixel);

                    for (auto index = 0; index < numTexels; ++index)
                    {
                        auto expected = originalGrass(
                            ground.cover, gridAt(4.f + pixel * (float) index, z));
                        auto& drawn = texels[index];

                        check(isNear(drawn.colour.x, expected.colour.x));
                        check(isNear(drawn.colour.y, expected.colour.y));
                        check(isNear(drawn.colour.z, expected.colour.z));
                        check(std::abs(drawn.alpha - expected.alpha) < 0.01f);
                    }
                }
            }
        });

auto tScansSlots = test("GroundScans/groundShaderFitsDirect3DsSlots") =
    whereThereIsAGpu(
        []
        {
            constexpr auto numTextureSlots = 16;
            constexpr auto numSamplerSlots = 8;
            auto shader = MeshShader {};
            auto& graph = shader.graph();
            auto numSamplers = 0;

            std::printf("The ground's shader has %d textures and samplers\n",
                        graph.textureCount());
            check(graph.textureCount() <= numTextureSlots);

            for (auto slot = 0; slot < graph.textureCount(); ++slot)
                if (graph.textureAccess(slot) == eacp::GPU::TextureAccess::Sampler)
                {
                    check(slot < numSamplerSlots);
                    ++numSamplers;
                }

            check(numSamplers == 2);
        });

auto tScansAverage = test("GroundScans/averageColoursAreTheOriginals") =
    whereThereIsAGpu(
        []
        {
            constexpr auto numLines = 48;
            auto view = GroundScansView {};

            for (auto& ground: scannedCovers)
                for (auto pixel: {0.01f, 0.05f, 0.4f})
                {
                    auto sum = Vec3 {};

                    for (auto line = 0; line < numLines; ++line)
                    {
                        auto start =
                            Vec3 {-3.7f * (float) line, 0.f, 11.3f * (float) line};

                        for (auto& texel: view.eastwards(ground, start, pixel))
                            sum += texel.colour;
                    }

                    auto mean = sum * (1.f / (numLines * numTexels));
                    check(std::abs(mean.x / ground.average.x - 1.f) < 0.1f);
                    check(std::abs(mean.y / ground.average.y - 1.f) < 0.1f);
                    check(std::abs(mean.z / ground.average.z - 1.f) < 0.1f);
                }
        });

auto tScansScale = test("GroundScans/grainLiesWhereTheOriginalsDoes") =
    whereThereIsAGpu(
        []
        {
            auto view = GroundScansView {};

            for (auto& ground: scannedCovers)
            {
                auto likeness = likenessTo(view, ground, 1.f);
                check(likeness > 0.5);
                check(std::abs(likenessTo(view, ground, 1.1f)) < 0.5 * likeness);
                check(std::abs(likenessTo(view, ground, 0.9f)) < 0.5 * likeness);
            }
        });

auto tScansGrain = test("GroundScans/grainShowsUpClose") = whereThereIsAGpu(
    []
    {
        constexpr auto start = Vec3 {3.f, 0.f, -8.f};
        constexpr auto pixel = 0.004f;
        auto scanned = GroundScansView {};
        auto plain = GroundScansView {false};

        for (auto& ground: scannedCovers)
            check(spreadOf(scanned.eastwards(ground, start, pixel))
                  > 1.1 * spreadOf(plain.eastwards(ground, start, pixel)));
    });

auto tScansKerbFace = test("GroundScans/kerbFacesHaveGrainInsteadOfStripes") =
    whereThereIsAGpu(
        []
        {
            constexpr auto kerbHeight = 0.145f;
            auto view = GroundScansView {};
            auto texels =
                view.downKerbFace({3.f, 7.f, -8.f}, kerbHeight / numTexels);

            check(spreadOf(texels) > 0.05);
        });

// So neither their repeats nor any shimmer of theirs can show from there on.
auto tScansFade = test("GroundScans/areGoneFrom100MetresUp") = whereThereIsAGpu(
    []
    {
        constexpr auto start = Vec3 {3.f, 0.f, -8.f};
        constexpr auto pixelFrom100Metres = 0.14f;
        auto scanned = GroundScansView {};
        auto plain = GroundScansView {false};

        for (auto& ground: scannedCovers)
            for (auto pixel: {pixelFrom100Metres, 0.3f, 1.f, 3.f})
            {
                auto drawn = scanned.eastwards(ground, start, pixel);
                auto expected = plain.eastwards(ground, start, pixel);

                for (auto index = 0; index < numTexels; ++index)
                {
                    auto change =
                        drawn[index].colour.y / expected[index].colour.y - 1.f;
                    check(std::abs(change) < 0.002f);
                    check(std::abs(drawn[index].alpha - expected[index].alpha)
                          < 0.0001f);
                }
            }
    });
} // namespace GroundScansTests
