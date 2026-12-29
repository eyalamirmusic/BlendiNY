#include "GroundNoiseReference.h"
#include "GroundPatternShader.h"
#include "Offscreen.h"
#include "RoadCoverReference.h"

#include <blendiny/Render/RoadWearMap.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace RoadCoversTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto numTexels = 512;
constexpr auto plainAsphalt = Vec3 {0.0953f, 0.0931f, 0.0908f};
constexpr auto pointsPerSide = 33;
constexpr auto east = Vec3 {1.f, 0.f, 0.f};

struct OnGrid
{
    double x = 0.0;
    double y = 0.0;
};

OnGrid onGrid(double x, double z)
{
    return {0.998027 * x - 0.062791 * z, 0.062791 * x + 0.998027 * z};
}

const GroundTextures& textures()
{
    static const auto loaded = GroundTextures {GroundTextureLevels::embedded()};
    return loaded;
}

eacp::Vector<CellCover> someCovers()
{
    return CellCovers {}.coversBetween({20.f, 20.f}, {300.f, 300.f});
}

struct CoverView
{
    explicit CoverView(bool withCovers, bool withTextures = true)
        : map(pointsPerSide, pointsPerSide, {})
    {
        if (withCovers)
            for (auto& cover: someCovers())
                map.addCover(cover.cell);

        wear.emplace(map);
        view.shader.ground.show(*wear);

        if (withTextures)
            view.shader.ground.show(textures());
    }

    // Eastwards, with its middle at `middle`.
    eacp::Vector<FloatTexel> across(const Vec2& middle, float pixel)
    {
        view.shader.lookAlong(
            {middle.x - pixel * numTexels / 2, 0.f, middle.y}, east, pixel);
        view.shader.albedo = plainAsphalt;
        view.shader.cover = (float) GroundCover::Asphalt;
        return view.texels();
    }

    RoadWearMap map;
    std::optional<RoadWearTextures> wear;
    FloatView<GroundPatternShader> view {numTexels};
};

float largestDifference(const eacp::Vector<FloatTexel>& a,
                        const eacp::Vector<FloatTexel>& b)
{
    auto most = 0.f;

    for (auto index = 0; index < a.size(); ++index)
        most = std::max({most,
                         std::abs(a[index].colour.y / b[index].colour.y - 1.f),
                         std::abs(a[index].alpha - b[index].alpha)});

    return most;
}
} // namespace

auto tPlaces = test("RoadCovers/lieWhereTheOriginalHasThem") = []
{
    auto covers = CellCovers {};
    auto numCovers = 0;

    for (auto row = -90; row < 90; ++row)
        for (auto column = -90; column < 90; ++column)
        {
            auto cover = covers.coverIn({column, row});
            auto expected = RoadCoverReference::coverIn(column, row);
            check(cover.has_value() == expected.has_value());

            if (!cover || !expected)
                continue;

            auto drawn = onGrid(cover->middle.x, cover->middle.y);
            check(std::abs(drawn.x - expected->x) < 0.002);
            check(std::abs(drawn.y - expected->y) < 0.002);
            check(std::abs(cover->radius - expected->radius) < 0.0001);
            ++numCovers;
        }

    // 53% of the cells, and half of another 13%.
    check(numCovers > 180 * 180 * 57 / 100);
    check(numCovers < 180 * 180 * 63 / 100);
};

auto tBetween = test("RoadCovers/rectanglesHoldTheirOwnCoversOnly") = []
{
    auto covers = CellCovers {};
    auto whole = covers.coversBetween({-160.f, -320.f}, {160.f, 0.f});
    auto west = covers.coversBetween({-160.f, -320.f}, {0.f, 0.f});
    auto rest = covers.coversBetween({0.f, -320.f}, {160.f, 0.f});

    check(whole.size() > 400);
    check(west.size() + rest.size() == whole.size());

    for (auto& cover: west)
        check(cover.middle.x >= -160.f && cover.middle.x < 0.f
              && cover.middle.y >= -320.f && cover.middle.y < 0.f);
};

auto tBits = test("RoadCovers/shareTheMapWithLanes") = []
{
    auto map = RoadWearMap {pointsPerSide, pointsPerSide, {}};
    auto lane = LaneCell::passing(0.f, -1.f, 1.25f, 7);
    auto covers = someCovers();
    auto bytes = map.gpuBytes();

    map.setLane(40, 40, lane);
    auto before = map.points;

    for (auto& cover: covers)
        map.addCover(cover.cell);

    map.addCover({-1000, 3});
    map.setLane(41, 41, lane);
    check(map.gpuBytes() == bytes + 64);

    auto numBits = 0;

    for (auto index = 0; index < map.points.size(); ++index)
    {
        auto added = map.points[index] ^ before[index];
        check(added == 0 || (index % 4 == 2 && added % firstCoverBit == 0));

        for (auto bit = firstCoverBit; bit < 256; bit *= 2)
            numBits += (added & bit) != 0 ? 1 : 0;
    }

    // None shares its bit with another.
    check(numBits == covers.size());
};

auto tIron = test("RoadCovers/ironIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.0018f;
        auto view = CoverView {true};
        auto numCompared = 0;
        auto numClose = 0;
        auto sum = Vec3 {};
        auto expectedSum = Vec3 {};
        auto covers = someCovers();

        for (auto index = 0; index < std::min(covers.size(), 60); ++index)
        {
            auto& cover = covers[index];
            auto [column, row] = cover.cell;
            auto reference = RoadCoverReference::coverIn(column, row).value();
            auto z = cover.middle.y + 0.11f * (float) (index % 5 - 2);
            auto texels = view.across({cover.middle.x, z}, pixel);

            for (auto texel = 0; texel < numTexels; ++texel)
            {
                auto x = (double) cover.middle.x
                         + (double) pixel * (texel - numTexels / 2);
                auto at = onGrid(x, z);
                auto fromMiddle = std::hypot(at.x - reference.x, at.y - reference.y);

                if (fromMiddle > reference.radius - 0.004)
                    continue;

                auto expected = RoadCoverReference::ironAt(column, row, at.x, at.y);
                auto& drawn = texels[texel];
                ++numCompared;
                sum += drawn.colour;
                expectedSum += expected.colour;

                if (std::abs(drawn.colour.y - expected.colour.y) < 0.02f
                    && std::abs(drawn.alpha - expected.roughness) < 0.05f)
                    ++numClose;
            }
        }

        std::printf("Iron: %d of %d places are close, green %.4f for %.4f\n",
                    numClose,
                    numCompared,
                    sum.y / (float) numCompared,
                    expectedSum.y / (float) numCompared);

        check(numCompared > 10000);
        check(numClose > numCompared * 9 / 10);
        check(std::abs(sum.x / expectedSum.x - 1.f) < 0.03f);
        check(std::abs(sum.y / expectedSum.y - 1.f) < 0.03f);
        check(std::abs(sum.z / expectedSum.z - 1.f) < 0.03f);
    });

auto tRoad = test("RoadCovers/leaveTheRoadAroundThemAsItWas") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.006f;
        auto covered = CoverView {true};
        auto plain = CoverView {false};
        auto covers = someCovers();

        for (auto index = 0; index < 20; ++index)
        {
            auto& middle = covers[index].middle;
            auto drawn = covered.across(middle, pixel);
            auto road = plain.across(middle, pixel);
            auto numChanged = 0;

            for (auto texel = 0; texel < numTexels; ++texel)
            {
                auto fromMiddle = std::abs((float) (texel - numTexels / 2) * pixel);
                auto isChanged = drawn[texel].colour != road[texel].colour;
                numChanged += isChanged ? 1 : 0;

                if (fromMiddle > 1.4f)
                    check(!isChanged);
            }

            check(numChanged > 100);
        }
    });

auto tMarks = test("RoadCovers/someHaveUtilityMarksAroundThem") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.006f;
        auto covered = CoverView {true};
        auto plain = CoverView {false};
        auto numMarked = 0;
        auto covers = someCovers();

        for (auto& cover: covers)
        {
            auto drawn = covered.across(cover.middle, pixel);
            auto road = plain.across(cover.middle, pixel);
            auto numChanged = 0;

            for (auto texel = 0; texel < numTexels; ++texel)
                if (std::abs((float) (texel - numTexels / 2) * pixel) > 0.71f
                    && drawn[texel].colour != road[texel].colour)
                    ++numChanged;

            auto [r, g, b, a] =
                GroundNoiseReference::texelAt(cover.cell.column, cover.cell.row);
            auto mayHaveMarks = b > 0.744 && 0.448 + 1.162 * a > 0.913;
            check(mayHaveMarks || numChanged == 0);
            numMarked += numChanged > 0 ? 1 : 0;
        }

        std::printf("%d of %d covers have marks on the line through their middle\n",
                    numMarked,
                    covers.size());
        check(numMarked > covers.size() / 25);
    });

auto tNotLoaded = test("RoadCovers/waitForTheirTexture") = whereThereIsAGpu(
    []
    {
        auto covered = CoverView {true, false};
        auto plain = CoverView {false, false};
        auto middle = someCovers().front().middle;

        check(largestDifference(covered.across(middle, 0.004f),
                                plain.across(middle, 0.004f))
              < 0.001f);
    });

auto tFade = test("RoadCovers/fadeIntoTheRoadFarAway") = whereThereIsAGpu(
    []
    {
        auto covered = CoverView {true};
        auto plain = CoverView {false};
        auto covers = someCovers();
        auto most = std::array {0.f, 0.f, 0.f};
        auto pixels = std::array {0.02f, 0.2f, 0.4f};

        for (auto index = 0; index < 20; ++index)
            for (auto size = std::size_t {}; size < pixels.size(); ++size)
            {
                auto& middle = covers[index].middle;
                most[size] =
                    std::max(most[size],
                             largestDifference(covered.across(middle, pixels[size]),
                                               plain.across(middle, pixels[size])));
            }

        std::printf("Covers change the road by up to %.3f, %.3f and %.3f\n",
                    most[0],
                    most[1],
                    most[2]);

        check(most[0] > 0.3f);
        check(most[1] < most[0]);
        check(most[2] == 0.f);
    });

auto tSteady = test("RoadCovers/doNotShimmer") = whereThereIsAGpu(
    []
    {
        auto view = CoverView {true};
        auto covers = someCovers();

        for (auto pixel: {0.03f, 0.08f, 0.15f, 0.25f})
        {
            auto sum = 0.f;
            auto count = 0;

            for (auto index = 0; index < 20; ++index)
            {
                auto& middle = covers[index].middle;
                auto before = view.across(middle, pixel);
                auto after = view.across(
                    {middle.x + pixel * 0.1f, middle.y + pixel * 0.1f}, pixel);
                auto reach = std::max((int) (0.4f / pixel), 1);

                for (auto texel = numTexels / 2 - reach;
                     texel <= numTexels / 2 + reach;
                     ++texel, ++count)
                    sum += std::abs(after[texel].colour.y / before[texel].colour.y
                                    - 1.f);
            }

            std::printf("%.2f m to a pixel: a tenth of one changes covers by %.4f\n",
                        pixel,
                        sum / (float) count);
            check(sum / (float) count < 0.08f);
        }
    });
} // namespace RoadCoversTests
