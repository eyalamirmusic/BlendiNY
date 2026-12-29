#include "GroundPatternShader.h"
#include "SohoStoneReference.h"

#include <blendiny/Render/SohoStone.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace SohoStoneTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;
using SohoStoneReference::Place;
using SohoStoneReference::Stone;

namespace
{
constexpr auto numPixels = 512;
constexpr auto finePixel = 0.0009;
constexpr auto granite = Vec3 {0.847f, 0.799f, 0.737f};
constexpr auto slabAverage = Vec3 {0.3013f, 0.2356f, 0.1792f};

// The east kerb of Greene Street, with a kerb stone and two rows of slabs. All have
// joints at multiples of 1.6 m of z.
constexpr auto kerbX = 4.36;
constexpr auto slabLength = 1.6;
constexpr auto rows = std::array {0.0, 0.23, 1.85, 3.34};

struct Spot
{
    double fromKerb = 0.0;
    double z = 0.0;
};

Place placeAt(const Spot& spot)
{
    auto slabs = spot.z / slabLength;
    auto toJoint = std::abs(slabs - std::round(slabs)) * slabLength;

    for (auto row: rows)
        toJoint = std::min(toJoint, std::abs(spot.fromKerb - row));

    return {kerbX + spot.fromKerb, spot.z, spot.fromKerb, toJoint};
}

struct StoneView
{
    StoneView()
    {
        view.shader.albedo = granite;
        view.shader.cover = (float) GroundCover::SohoGranite;
    }

    void showSlabAt(const Spot& spot)
    {
        auto end = std::ranges::upper_bound(rows, spot.fromKerb);
        auto start = std::prev(end);
        auto middleZ = (std::floor(spot.z / slabLength) + 0.5) * slabLength;

        view.shader.showSlab(
            {(float) (kerbX + (*start + *end) / 2.0), 0.f, (float) middleZ},
            {(float) (*end - *start), 0.f, (float) slabLength});
    }

    // Side by side away from the kerb.
    eacp::Vector<FloatTexel> awayFromKerb(const Spot& start, double pixel)
    {
        auto place = placeAt(start);
        showSlabAt(start);
        view.shader.lookAlong(
            {(float) place.x, 0.f, (float) place.z}, {1.f, 0.f, 0.f}, (float) pixel);
        return view.texels();
    }

    FloatView<GroundPatternShader> view {numPixels};
};

Spot moved(const Spot& start, double fromKerb)
{
    return {start.fromKerb + fromKerb, start.z};
}

bool isNear(const Vec3& a, const Vec3& b, float tolerance)
{
    return std::abs(a.x - b.x) < tolerance && std::abs(a.y - b.y) < tolerance
           && std::abs(a.z - b.z) < tolerance;
}

Vec3 colourOf(const FloatTexel& texel)
{
    return {texel.colour.x, texel.colour.y, texel.colour.z};
}

// From the kerb to the building in strips, at places along the block.
template <typename Work>
void forEachStrip(const Work& work)
{
    for (auto line = 0; line < 42; ++line)
        work(Spot {0.17 + 0.45 * (line % 7), -121.37 + 2.23 * line});
}

double linearFrom(std::uint8_t byte)
{
    auto encoded = byte / 255.0;
    return encoded <= 0.04045 ? encoded / 12.92
                              : std::pow((encoded + 0.055) / 1.055, 2.4);
}

// Blended between texels, as the original samples its picture.
Vec3 scanAt(const eacp::GPU::MipChain& chain, const Place& place)
{
    auto x = place.x * 0.59 * groundScanSize - 0.5;
    auto y = place.z * 0.59 * groundScanSize - 0.5;
    auto shareX = x - std::floor(x);
    auto shareY = y - std::floor(y);

    auto channelAt = [&](int channel)
    {
        auto texel = [&](int right, int down)
        {
            auto column = ((int) std::floor(x) + right) & (groundScanSize - 1);
            auto row = ((int) std::floor(y) + down) & (groundScanSize - 1);
            return linearFrom(
                chain.levels[0][(row * groundScanSize + column) * 4 + channel]);
        };

        return (float) std::lerp(std::lerp(texel(0, 0), texel(1, 0), shareX),
                                 std::lerp(texel(0, 1), texel(1, 1), shareX),
                                 shareY);
    };

    return {channelAt(0), channelAt(1), channelAt(2)};
}
} // namespace

auto tFormula = test("SohoStone/isTheOriginals") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};
        auto numClose = 0;
        auto numCompared = 0;
        auto numStained = 0;
        auto numCloseStained = 0;
        auto sum = 0.f;
        auto expectedSum = 0.f;

        forEachStrip(
            [&](const Spot& start)
            {
                auto drawn = view.awayFromKerb(start, finePixel);

                for (auto index = 0; index < numPixels; ++index)
                {
                    auto place = placeAt(moved(start, finePixel * index));
                    auto expected = stoneAt(place, granite, slabAverage);
                    auto& texel = drawn[index];
                    auto isClose =
                        isNear(colourOf(texel), expected.colour, 0.012f)
                        && std::abs(texel.alpha - expected.roughness) < 0.01f;

                    ++numCompared;
                    numClose += isClose ? 1 : 0;
                    sum += texel.colour.y;
                    expectedSum += expected.colour.y;

                    if (expected.stain > 0.2f)
                    {
                        ++numStained;
                        numCloseStained += isClose ? 1 : 0;
                    }
                }
            });

        std::printf("Stone: %d of %d close, stained %d of %d, sum %.4f, mean %.4f\n",
                    numClose,
                    numCompared,
                    numCloseStained,
                    numStained,
                    sum / expectedSum,
                    sum / (float) numCompared);
        check(numClose > numCompared * 9 / 10);
        check(numStained > 500);
        check(numCloseStained > numStained * 9 / 10);
        check(std::abs(sum / expectedSum - 1.f) < 0.01f);
    });

auto tNormal = test("SohoStone/reliefIsTheOriginals") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};
        view.view.shader.showsNormal = 1.f;
        auto numClose = 0;
        auto numCompared = 0;

        forEachStrip(
            [&](const Spot& start)
            {
                auto drawn = view.awayFromKerb(start, finePixel);

                for (auto index = 0; index < numPixels; ++index)
                {
                    auto place = placeAt(moved(start, finePixel * index));
                    auto expected = stoneAt(place, granite, slabAverage);

                    ++numCompared;
                    numClose +=
                        isNear(colourOf(drawn[index]), expected.normal, 0.004f) ? 1
                                                                                : 0;
                }
            });

        std::printf("Relief: %d of %d close\n", numClose, numCompared);
        check(numClose > numCompared * 9 / 10);
    });

auto tKerbFace = test("SohoStone/kerbFaceIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto outward = Vec3 {-1.f, 0.f, 0.f};
        auto view = StoneView {};
        auto& shader = view.view.shader;
        shader.cover = (float) GroundCover::SohoKerbFace;
        shader.bareNormal = outward;

        for (auto showsNormal: {false, true})
        {
            shader.showsNormal = showsNormal ? 1.f : 0.f;
            auto numClose = 0;
            auto numCompared = 0;

            for (auto line = 0; line < 42; ++line)
            {
                auto y = 6.2 + 0.005 * line;
                auto z = -121.37 + 2.23 * line;
                auto stone = std::floor(z / slabLength);
                auto middleZ = (float) ((stone + 0.5) * slabLength);

                shader.showSlab({(float) kerbX, 0.f, middleZ},
                                {1.f, 0.f, (float) slabLength});
                shader.start = Vec3 {(float) kerbX, (float) y, (float) z};
                shader.stepRight = Vec3 {0.f, 0.f, (float) finePixel};
                shader.stepDown = Vec3 {0.f, (float) -finePixel, 0.f};
                auto drawn = view.view.texels();

                for (auto index = 0; index < numPixels; ++index)
                {
                    auto place = placeAt({0.0, z + finePixel * index});

                    if (std::floor(place.z / slabLength) != stone)
                        continue;

                    auto along = place.z / slabLength;
                    place.x = kerbX - y;
                    place.toJoint = std::abs(along - std::round(along)) * slabLength;
                    place.outward = outward;

                    auto expected = stoneAt(place, granite, slabAverage);
                    auto colour = colourOf(drawn[index]);

                    ++numCompared;
                    numClose +=
                        (showsNormal ? isNear(colour, expected.normal, 0.004f)
                                     : isNear(colour, expected.colour, 0.012f))
                            ? 1
                            : 0;
                }
            }

            std::printf("Kerb face: %d of %d close\n", numClose, numCompared);
            check(numClose > numCompared * 9 / 10);
        }
    });

auto tScan = test("SohoStone/showsTheOriginalsScan") = whereThereIsAGpu(
    []
    {
        auto levels = GroundTextureLevels::embedded();
        auto textures = GroundTextures {levels};
        auto view = StoneView {};
        view.view.shader.ground.show(textures);
        auto error = 0.f;
        auto errorWithoutScan = 0.f;

        forEachStrip(
            [&](const Spot& start)
            {
                auto drawn = view.awayFromKerb(start, finePixel);

                for (auto index = 0; index < numPixels; ++index)
                {
                    auto place = placeAt(moved(start, finePixel * index));
                    auto expected =
                        stoneAt(place, granite, scanAt(levels.srgbSlab, place));
                    auto even = stoneAt(place, granite, slabAverage);
                    auto green = drawn[index].colour.y;

                    error += std::abs(green - expected.colour.y);
                    errorWithoutScan += std::abs(green - even.colour.y);
                }
            });

        std::printf("Scan: off by %.5f, without it %.5f\n",
                    error / (42.f * numPixels),
                    errorWithoutScan / (42.f * numPixels));
        check(error < errorWithoutScan * 0.2f);
    });

auto tTint = test("SohoStone/takesItsTintFromTheVertices") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};
        auto start = Spot {0.9, -73.0};
        auto averageOf = [&](const Vec3& tint)
        {
            view.view.shader.albedo = tint;
            auto sum = Vec3 {};

            for (auto& texel: view.awayFromKerb(start, 0.004))
                sum = sum + colourOf(texel);

            return sum * (1.f / numPixels);
        };

        auto white = averageOf({1.f, 1.f, 1.f});
        auto blue = averageOf({0.4f, 0.5f, 0.7f});

        check(std::abs(blue.x / white.x - 0.4f) < 0.02f);
        check(std::abs(blue.y / white.y - 0.5f) < 0.02f);
        check(std::abs(blue.z / white.z - 0.7f) < 0.02f);
    });

auto tBare = test("SohoStone/hasNoJointsUnderTheSlabs") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};
        auto greenAcrossTheMiddleJoint = [&](GroundCover cover)
        {
            view.view.shader.cover = (float) cover;
            return view.awayFromKerb({1.85, -72.7}, finePixel)[0].colour.y;
        };

        check(greenAcrossTheMiddleJoint(GroundCover::SohoGranite)
              < greenAcrossTheMiddleJoint(GroundCover::SohoStone) * 0.7f);
    });

auto tFar = test("SohoStone/slabsTakeTheTintOfTheirLotFarAway") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};
        auto greenOf = [&](GroundCover cover, float tint, float pixel)
        {
            view.view.shader.cover = (float) cover;
            view.view.shader.albedo = Vec3 {tint, tint, tint};
            return view.awayFromKerb({0.9, -72.7}, pixel)[0].colour.y;
        };

        using enum GroundCover;

        for (auto cover: {SohoGranite, SohoBluestone, SohoCement, SohoKerbStone})
        {
            check(greenOf(cover, 0.8f, 0.01f) > greenOf(cover, 0.4f, 0.01f) * 1.5f);
            check(std::abs(greenOf(cover, 0.8f, 3.f) - greenOf(cover, 0.4f, 3.f))
                  < 0.001f);
        }

        check(greenOf(SohoBluestone, 0.8f, 3.f)
              < greenOf(SohoCement, 0.8f, 3.f) * 0.7f);
    });

auto tCalm = test("SohoStone/fadesBeforeItShimmers") = whereThereIsAGpu(
    []
    {
        auto view = StoneView {};

        // Each pixel from the slab under its centre, as when drawing a mesh.
        auto along = [&](double z, double pixel)
        {
            constexpr auto fromKerb = 1.1;
            constexpr auto length = 100.0;
            auto pixels = eacp::Vector<FloatTexel>(numPixels);

            for (auto slabZ = z; slabZ < z + length + slabLength;
                 slabZ += slabLength)
            {
                view.showSlabAt({fromKerb, slabZ});
                view.view.shader.lookAlong(
                    {(float) (kerbX + fromKerb), 0.f, (float) z},
                    {0.f, 0.f, 1.f},
                    (float) pixel);
                auto drawn = view.view.texels();

                for (auto index = 0; index < numPixels; ++index)
                    if (std::floor((z + pixel * index) / slabLength)
                        == std::floor(slabZ / slabLength))
                        pixels[index] = drawn[index];
            }

            return pixels;
        };

        for (auto pixel: {0.05, 0.12, 0.24, 1.0})
        {
            auto before = along(-120.0, pixel);
            auto after = along(-120.0 + pixel * 0.1, pixel);
            auto numOnSidewalk = std::min(numPixels, (int) (100.0 / pixel));
            auto most = 0.f;
            auto sum = 0.f;

            for (auto index = 0; index < numOnSidewalk; ++index)
            {
                auto change =
                    std::abs(after[index].colour.y / before[index].colour.y - 1.f);
                most = std::max(most, change);
                sum += change;
            }

            std::printf("%.2f m to a pixel: a tenth of one changes %.4f, at most "
                        "%.4f\n",
                        pixel,
                        sum / (float) numOnSidewalk,
                        most);
            check(sum / (float) numOnSidewalk < 0.02f);
            check(most < 0.2f);
        }
    });
} // namespace SohoStoneTests
