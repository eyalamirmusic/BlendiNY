// The reference is ported from city/walls.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "FacadeScene.h"

#include <blendiny/Render/WallField.h>

#include <array>
#include <cmath>

using namespace nano;

namespace WallMaterialTests
{
using namespace RenderTests;
using namespace RenderTests::Facades;

namespace
{
constexpr auto oldTenement = 1;
constexpr auto officeWithPanels = 7;
constexpr auto redBrick = std::uint8_t {3};
constexpr auto limestone = std::uint8_t {20};

constexpr auto storey = 3.5f;
constexpr auto aboveTheStreet = 30.f;
constexpr auto brickWidth = 0.206f;
constexpr auto brickHeight = 0.068f;

struct WallSample
{
    int type = oldTenement;
    std::uint8_t tint = redBrick;
    unsigned seed = plainSeed;
};

constexpr auto brickWall = WallSample {};
constexpr auto stoneWall = WallSample {.tint = limestone};

// Without windows, so that all of it is masonry.
WallMesh blankWall(const WallSample& sample, float width = 60.f, int storeys = 16)
{
    auto wall = streetWall(width, storey * (float) storeys, storeys + 1);
    wall.frontage = partyWall;
    wall.floorY = aboveTheStreet;

    auto mesh = meshOf(wall, sample.type, 0.f, sample.seed);
    mesh.buildings[0].tint = sample.tint;
    return mesh;
}

float smoothly(float from, float to, float value)
{
    auto share = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return share * share * (3.f - 2.f * share);
}

float fraction(float value)
{
    return value - std::floor(value);
}

// The original's formulas, worked out at single points. Green only, as shares of
// the palette colour.
struct ReferenceMaterial
{
    using Texel = std::array<float, 4>;

    Texel fieldAt(float along, float up) const
    {
        auto x = along * wallFieldSize - 0.5f;
        auto y = up * wallFieldSize - 0.5f;
        auto left = (int) std::floor(x);
        auto below = (int) std::floor(y);
        auto wrapped = [](int texel)
        { return (texel % wallFieldSize + wallFieldSize) % wallFieldSize; };

        auto blended = Texel {};

        for (auto row: {0, 1})
            for (auto column: {0, 1})
            {
                auto share = std::abs(1.f - (float) column - fraction(x))
                             * std::abs(1.f - (float) row - fraction(y));
                auto texel =
                    wrapped(below + row) * wallFieldSize + wrapped(left + column);

                for (auto channel = 0; channel < 4; ++channel)
                    blended[(std::size_t) channel] +=
                        share * (float) bytes[4 * texel + channel] / 255.f;
            }

        return blended;
    }

    // Joints in stone fade out as the pixel grows.
    float albedoAt(const WallSample& sample,
                   float along,
                   float up,
                   float pixel = 0.005f) const
    {
        auto seed = (float) sample.seed;
        auto masonry = fieldAt(along / 4.944f, up / 4.352f);
        auto patina = fieldAt(along / 18.42f + fraction(seed * 0.019f),
                              up / 27.11f + fraction(seed * 0.021f));
        auto streak = fieldAt(along / 2.39f, up / 18.33f)[3];

        auto salt = smoothly(0.41f, 0.89f, 0.73f * patina[2] + 0.37f * streak);
        auto variation = 1.f + (masonry[3] - 0.5f) * 0.17f
                         + (masonry[2] - 0.5f) * 0.13f + (patina[2] - 0.5f) * 0.2f
                         - 0.16f * salt;

        if (sample.type == officeWithPanels)
            return variation * (0.38f + 0.62f * 0.371f / paletteAlbedo);

        constexpr auto exposed = 0.752f;

        if (sample.tint > 15)
            return exposed * variation
                   * (1.f
                      - 0.28f * stoneJointAt(along, up)
                            * (1.f - smoothly(0.068f, 0.34f, pixel)));

        auto brick = variation * (1.f + (masonry[0] - 0.5f) * 0.58f);
        auto pointing = (0.127f * 0.81f / paletteAlbedo + 0.19f)
                        * (1.f + 0.18f * (patina[3] - 0.5f));
        auto mortar = masonry[1] * 0.86f;

        return exposed * (brick * (1.f - mortar) + pointing * mortar);
    }

    // As sharp as the closest pixels draw it.
    static float stoneJointAt(float along, float up)
    {
        constexpr auto pixel = 0.005f;
        auto onLine = [](float distance, float pitch, float halfWidth)
        {
            auto fromLine =
                std::abs(distance - std::round(distance / pitch) * pitch);
            return std::clamp((halfWidth - fromLine) / pixel + 0.5f, 0.f, 1.f);
        };

        auto y = fraction(up / storey) * storey;
        auto lines = storey / std::floor(storey * 2.3f + 0.5f);
        auto stagger = std::fmod(std::floor(y / lines), 2.f) * 0.54f;

        return std::max(onLine(y, lines, 0.009f),
                        onLine(along + stagger, 1.08f, 0.007f));
    }

    eacp::Vector<std::uint8_t> bytes = wallFieldBytes();
    float paletteAlbedo = std::pow((palette.g + 0.055f) / 1.055f, 2.4f);
};

const ReferenceMaterial& reference()
{
    static const auto instance = ReferenceMaterial {};
    return instance;
}

struct WallPatch
{
    float along = 0.f;
    float up = 0.f;
    float width = 0.f;
    float height = 0.f;
};

// Shares of the palette colour, with the origin at the wall's foot.
struct PatchAlbedo
{
    PatchAlbedo(FacadeView& facade, const AlbedoScale& scale, const WallPatch& patch)
    {
        auto image = facade.imageOf(patch.along + patch.width * 0.5f,
                                    aboveTheStreet + patch.up + patch.height * 0.5f,
                                    patch.width,
                                    patch.height);

        forEachPixel([&](int x, int y)
                     { at(x, imageSize - 1 - y) = scale.shareOf(image.at(x, y)); });
    }

    float& at(int x, int y) { return shares[(std::size_t) (y * imageSize + x)]; }
    float at(int x, int y) const
    {
        return shares[(std::size_t) (y * imageSize + x)];
    }

    float mean() const
    {
        auto sum = 0.f;

        for (auto share: shares)
            sum += share;

        return sum / (float) shares.size();
    }

    float contrast() const
    {
        auto sum = 0.f;

        for (auto share: shares)
            sum += (share - mean()) * (share - mean());

        return std::sqrt(sum / (float) shares.size()) / mean();
    }

    std::array<float, imageSize * imageSize> shares {};
};

using Profile = std::array<float, imageSize>;

Profile acrossPatch(const PatchAlbedo& patch)
{
    auto profile = Profile {};
    forEachPixel([&](int x, int y)
                 { profile[(std::size_t) x] += patch.at(x, y) / imageSize; });
    return profile;
}

Profile upPatch(const PatchAlbedo& patch)
{
    auto profile = Profile {};
    forEachPixel([&](int x, int y)
                 { profile[(std::size_t) y] += patch.at(x, y) / imageSize; });
    return profile;
}

struct Joints
{
    int count = 0;

    // Pixels.
    float pitch = 0.f;
};

// The dark lines of a profile that has none at its ends.
Joints jointsIn(const Profile& profile)
{
    auto [darkest, brightest] = std::ranges::minmax(profile);
    auto limit = std::lerp(darkest, brightest, 0.35f);
    auto middles = eacp::Vector<float> {};
    auto start = -1;

    for (auto place = 0; place < imageSize; ++place)
    {
        auto isDark = profile[(std::size_t) place] < limit;

        if (isDark && start < 0)
            start = place;

        if (!isDark && start >= 0)
        {
            middles.add((float) (start + place) * 0.5f);
            start = -1;
        }
    }

    auto count = middles.size();
    auto pitch =
        count > 1 ? (middles[count - 1] - middles[0]) / (float) (count - 1) : 0.f;
    return {count, pitch};
}

// How alike a wall is to itself `lag` pixels further along, from 0 to 1.
float likenessAfter(const PatchAlbedo& patch, int lag)
{
    auto mean = patch.mean();
    auto products = 0.f;
    auto first = 0.f;
    auto second = 0.f;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x + lag < imageSize; ++x)
        {
            auto a = patch.at(x, y) - mean;
            auto b = patch.at(x + lag, y) - mean;
            products += a * b;
            first += a * a;
            second += b * b;
        }

    return products / std::sqrt(first * second);
}

float typicalDifference(const PatchAlbedo& a, const PatchAlbedo& b)
{
    auto sum = 0.f;

    for (auto index = std::size_t {0}; index < a.shares.size(); ++index)
    {
        auto difference = a.shares[index] - b.shares[index];
        sum += difference * difference;
    }

    return std::sqrt(sum / (float) a.shares.size());
}

bool isNear(float value, float expected, float tolerance)
{
    return std::abs(value - expected) <= tolerance;
}
} // namespace

auto tWallBricks = test("WallMaterial/bricksHaveTheirRealSize") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto numBricks = 6;
        constexpr auto numCourses = 8;
        constexpr auto rowWidth = brickWidth * numBricks;
        constexpr auto stackHeight = brickHeight * numCourses;

        // Bricks differ in tone, but not on average.
        constexpr auto numPatches = 16;

        auto scale = AlbedoScale {view};
        auto wall = FacadeView {
            view.scene.sampleCount(), blankWall(brickWall), WallColours::building};
        auto rows = Profile {};
        auto stacks = Profile {};

        auto addTo = [](Profile& sum, const Profile& profile)
        {
            for (auto place = std::size_t {0}; place < profile.size(); ++place)
                sum[place] += profile[place] / numPatches;
        };

        for (auto index = 0; index < numPatches; ++index)
        {
            auto coursesUp = (float) (2 * index) + 0.35f;
            auto bricksAlong = (float) index + 0.2f;

            addTo(rows,
                  acrossPatch({wall,
                               scale,
                               {.along = brickWidth * 0.25f,
                                .up = brickHeight * coursesUp,
                                .width = rowWidth,
                                .height = brickHeight * 0.3f}}));
            addTo(stacks,
                  upPatch({wall,
                           scale,
                           {.along = brickWidth * bricksAlong,
                            .up = brickHeight * 0.5f,
                            .width = brickWidth * 0.1f,
                            .height = stackHeight}}));
        }

        auto uprights = jointsIn(rows);
        check(uprights.count == numBricks);
        check(isNear(
            uprights.pitch * rowWidth / imageSize, brickWidth, 0.03f * brickWidth));

        auto beds = jointsIn(stacks);
        check(beds.count == numCourses);
        check(isNear(
            beds.pitch * stackHeight / imageSize, brickHeight, 0.03f * brickHeight));
    });

auto tWallFormula = test("WallMaterial/followsTheOriginalPointByPoint") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto patchSize = 0.25f;
        auto scale = AlbedoScale {view};

        for (const auto& sample: {brickWall,
                                  WallSample {.seed = 1'234'567},
                                  stoneWall,
                                  WallSample {.type = officeWithPanels}})
        {
            auto wall = FacadeView {
                view.scene.sampleCount(), blankWall(sample), WallColours::building};

            for (auto [along, up]: {std::pair {2.02f, 3.35f}, {31.f, 17.4f}})
            {
                auto patch =
                    PatchAlbedo {wall, scale, {along, up, patchSize, patchSize}};
                auto sum = 0.f;
                auto largest = 0.f;

                forEachPixel(
                    [&](int x, int y)
                    {
                        auto expected = reference().albedoAt(
                            sample,
                            along + ((float) x + 0.5f) / imageSize * patchSize,
                            up + ((float) y + 0.5f) / imageSize * patchSize);
                        auto difference = std::abs(patch.at(x, y) - expected);
                        sum += difference;
                        largest = std::max(largest, difference);
                    });

                auto mean = sum / (imageSize * imageSize);
                std::printf("Wall formula: type %d tint %d, off by %.4f, at most "
                            "%.4f\n",
                            sample.type,
                            sample.tint,
                            mean,
                            largest);
                check(mean < 0.006f);
                check(largest < 0.02f);
            }
        }
    });

auto tWallAverage = test("WallMaterial/averageColourIsTheOriginals") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto width = 40.f;
        constexpr auto height = 50.f;
        constexpr auto numPoints = 700;
        auto scale = AlbedoScale {view};

        for (const auto& sample: {brickWall, WallSample {.seed = 58}, stoneWall})
        {
            auto sum = 0.0;

            for (auto row = 0; row < numPoints; ++row)
                for (auto column = 0; column < numPoints; ++column)
                    sum += reference().albedoAt(
                        sample,
                        ((float) column + 0.5f) / numPoints * width,
                        ((float) row + 0.5f) / numPoints * height,
                        height / imageSize);

            auto expected = (float) (sum / (numPoints * numPoints));
            auto wall = FacadeView {
                view.scene.sampleCount(), blankWall(sample), WallColours::building};
            auto drawn = PatchAlbedo {wall, scale, {0.f, 0.f, width, height}}.mean();

            std::printf(
                "Wall average: %.4f, the original's %.4f\n", drawn, expected);
            check(isNear(drawn, expected, 0.01f * expected));
        }
    });

auto tWallRepeat = test("WallMaterial/doesNotRepeatVisiblyOver60Metres") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto width = 60.f;
        auto scale = AlbedoScale {view};
        auto wall = FacadeView {
            view.scene.sampleCount(), blankWall(brickWall), WallColours::building};
        auto patch = PatchAlbedo {wall, scale, {0.f, 0.f, width, 56.f}};

        for (auto metres: {wallFieldStreak.along,
                           wallFieldMasonry.along,
                           2.f * wallFieldMasonry.along,
                           wallFieldPatina.along})
        {
            auto lag = (int) std::lround(metres / width * imageSize);
            auto likeness = likenessAfter(patch, lag);
            std::printf("Wall repeat: %.2f alike after %.2f m, contrast %.3f\n",
                        likeness,
                        metres,
                        patch.contrast());
            check(likeness < 0.8f);
        }
    });

auto tWallFade = test("WallMaterial/fadesSmoothlyWithDistance") = onGpu(
    [](OffscreenView& view)
    {
        auto scale = AlbedoScale {view};

        for (const auto& sample: {brickWall, stoneWall})
        {
            auto wall = FacadeView {view.scene.sampleCount(),
                                    blankWall(sample, 400.f, 100),
                                    WallColours::building};
            auto patchAcross = [&](float size, float offset)
            {
                return PatchAlbedo {
                    wall, scale, {40.f + offset, 40.f + offset, size, size}};
            };

            auto before = patchAcross(1.f, 0.f).contrast();

            for (auto size = 1.25f; size < 300.f; size *= 1.25f)
            {
                auto pixel = size / imageSize;
                auto patch = patchAcross(size, 0.f);
                auto contrast = patch.contrast();
                check(std::abs(contrast - before) < 0.06f);
                before = contrast;

                if (pixel < 0.1f)
                    continue;

                auto moved = patchAcross(size, pixel * 0.25f);
                auto change = typicalDifference(patch, moved) / patch.mean();
                std::printf("Wall with %.2f m to a pixel: contrast %.3f, changes by "
                            "%.3f\n",
                            pixel,
                            contrast,
                            change);

                // Fine detail averaged over each pixel changes by 0.71 of its
                // contrast, and detail that shimmers by up to 1.41.
                check(change < 0.6f * contrast + 0.006f);
                check(isNear(patch.mean(), moved.mean(), 0.004f));
            }

            std::printf("Wall contrast far away: %.3f\n", before);
            check(before < 0.06f);
        }
    });

auto tWallStone = test("WallMaterial/stoneHasCoursesButNoBricks") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto coursesOfStorey = 8;
        constexpr auto courseHeight = storey / coursesOfStorey;
        constexpr auto numCourses = 4;
        constexpr auto height = courseHeight * numCourses;

        auto scale = AlbedoScale {view};
        auto wall = FacadeView {
            view.scene.sampleCount(), blankWall(stoneWall), WallColours::building};
        auto patch = PatchAlbedo {wall,
                                  scale,
                                  {.along = 0.1f,
                                   .up = courseHeight * 0.5f,
                                   .width = 4.f,
                                   .height = height}};

        auto beds = jointsIn(upPatch(patch));
        check(beds.count == numCourses);
        check(isNear(
            beds.pitch * height / imageSize, courseHeight, 0.03f * courseHeight));
    });

auto tWallGlass = test("WallMaterial/leavesTheGlassAlone") = onGpu(
    [](OffscreenView& view)
    {
        auto dark = Light {};
        dark.horizonFadeStart = 1'000.f;
        dark.horizonFadeEnd = 2'000.f;

        auto imageWith = [&](WallColours colours)
        {
            auto mesh = meshOf(streetWall(31.f, 35.f, 11), officeWithPanels);
            auto facade = FacadeView {view.scene.sampleCount(), mesh, colours};
            facade.walls.setLight(dark);
            return facade.imageOf(15.5f, 17.5f, 6.f, 7.f);
        };

        auto plain = imageWith(WallColours::plain);
        auto weathered = imageWith(WallColours::building);
        auto numDifferent = 0;

        forEachPixel(
            [&](int x, int y)
            {
                numDifferent += eacp::Testing::isNearColor(
                                    plain.at(x, y), weathered.at(x, y), 0.005f)
                                    ? 0
                                    : 1;
            });

        check(brightestOf(plain) > 0.2f);
        check(numDifferent == 0);
    });
} // namespace WallMaterialTests
