#include "GroundPatternShader.h"
#include "Offscreen.h"
#include "RoadWearReference.h"

#include <blendiny/Render/RoadWearMap.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace RoadWearTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto numTexels = 512;
constexpr auto averageAsphalt = Vec3 {0.0953f, 0.0931f, 0.0908f};

// 320 m from the origin along x and along z.
constexpr auto pointsPerSide = 33;

struct RoadWearView
{
    RoadWearView() = default;

    explicit RoadWearView(const RoadWearMap& map)
        : textures(map)
    {
        view.shader.ground.show(*textures);
    }

    // Square pixels, one after the other along a direction of length 1.
    eacp::Vector<FloatTexel> along(const Vec3& start,
                                   const Vec3& direction,
                                   float pixel,
                                   GroundCover cover = GroundCover::Asphalt)
    {
        view.shader.lookAlong(start, direction, pixel);
        view.shader.albedo = averageAsphalt;
        view.shader.cover = (float) cover;
        return view.texels();
    }

    std::optional<RoadWearTextures> textures;
    FloatView<GroundPatternShader> view {numTexels};
};

RoadWearMap evenRoad(std::uint8_t ageAndWear = 0x88)
{
    auto map = RoadWearMap {pointsPerSide, pointsPerSide, {}};

    for (auto row = 0; row < pointsPerSide; ++row)
        for (auto column = 0; column < pointsPerSide; ++column)
            map.setAgeAndWear(column, row, ageAndWear);

    return map;
}

struct TestLane
{
    Vec3 centre;
    Vec3 direction;
};

TestLane laneTowards(float degrees)
{
    auto angle = degrees * std::numbers::pi_v<float> / 180.f;
    return {{160.3f, 0.f, 159.1f}, {std::sin(angle), 0.f, -std::cos(angle)}};
}

RoadWearMap roadWith(const TestLane& lane)
{
    constexpr auto widestDistance = 3.86f;
    constexpr auto numCells = (pointsPerSide - 1) * laneCellsPerBlock;
    auto map = evenRoad();

    for (auto z = 0; z < numCells; ++z)
        for (auto x = 0; x < numCells; ++x)
        {
            auto fromCentre =
                Vec3 {((float) x + 0.5f) * laneCellSize - lane.centre.x,
                      0.f,
                      ((float) z + 0.5f) * laneCellSize - lane.centre.z};
            auto across =
                fromCentre.z * lane.direction.x - fromCentre.x * lane.direction.z;

            if (std::abs(across) < widestDistance)
                map.setLane(x,
                            z,
                            LaneCell::passing(lane.direction.x,
                                              lane.direction.z,
                                              across,
                                              LaneCell::mostUse));
        }

    return map;
}

// The green of the road across a lane, from 5.12 m to its left to as far to its
// right, relative to the same road without that lane, and averaged along it.
eacp::Vector<float> wearAcross(const TestLane& lane)
{
    constexpr auto pixel = 0.02f;
    constexpr auto numLines = 120;
    auto toTheRight = Vec3 {-lane.direction.z, 0.f, lane.direction.x};
    auto worn = RoadWearView {roadWith(lane)};
    auto fresh = RoadWearView {evenRoad()};
    auto sums = eacp::Vector<float>(numTexels);
    auto freshSums = eacp::Vector<float>(numTexels);

    for (auto index = 0; index < numLines; ++index)
    {
        auto start = lane.centre + lane.direction * ((float) index * 0.93f - 55.f)
                     - toTheRight * (pixel * numTexels / 2);
        auto wornTexels = worn.along(start, toTheRight, pixel);
        auto freshTexels = fresh.along(start, toTheRight, pixel);

        for (auto texel = 0; texel < numTexels; ++texel)
        {
            sums[texel] += wornTexels[texel].colour.y;
            freshSums[texel] += freshTexels[texel].colour.y;
        }
    }

    for (auto texel = 0; texel < numTexels; ++texel)
        sums[texel] /= freshSums[texel];

    return sums;
}

float averageBetween(const eacp::Vector<float>& across, float from, float to)
{
    auto texelAt = [](float metres)
    { return (int) std::lround(metres / 0.02f) + numTexels / 2; };

    auto sum = 0.f;
    auto count = 0;

    for (auto texel = texelAt(from); texel < texelAt(to); ++texel, ++count)
        sum += across[texel];

    return sum / (float) count;
}

// Where the dark band's weight lies, in metres to the right of the lane's centre.
float middleOfTrack(const eacp::Vector<float>& across, float from, float to)
{
    auto edge = std::max(averageBetween(across, from, from + 0.1f),
                         averageBetween(across, to - 0.1f, to));
    auto weights = 0.f;
    auto sum = 0.f;

    for (auto metres = from; metres < to; metres += 0.02f)
    {
        auto weight =
            std::max(edge - averageBetween(across, metres, metres + 0.02f), 0.f);
        weights += weight;
        sum += weight * (metres + 0.01f);
    }

    return sum / weights;
}

Vec3 averageOf(const eacp::Vector<FloatTexel>& texels)
{
    auto sum = Vec3 {};

    for (auto& texel: texels)
        sum += texel.colour;

    return sum * (1.f / (float) texels.size());
}

Vec3 averageOfRoad(RoadWearView& view, float pixel, int numLines)
{
    auto sum = Vec3 {};

    for (auto line = 0; line < numLines; ++line)
        sum += averageOf(view.along(
            {3.7f + 1.3f * (float) line, 0.f, 11.3f + 4.9f * (float) line},
            {1.f, 0.f, 0.f},
            pixel));

    return sum * (1.f / (float) numLines);
}

struct OnGrid
{
    double x = 0.0;
    double y = 0.0;
};

OnGrid onGrid(double x, double z)
{
    return {0.998027 * x - 0.062791 * z, 0.062791 * x + 0.998027 * z};
}
} // namespace

auto tTracks = test("RoadWear/tracksLieOneHalfAxleFromTheLanesCentre") =
    whereThereIsAGpu(
        []
        {
            for (auto degrees: {0.f, 3.6f, 61.f, 90.f, 208.f})
            {
                auto across = wearAcross(laneTowards(degrees));

                check(std::abs(middleOfTrack(across, -1.35f, -0.3f) + 0.804f)
                      < 0.09f);
                check(std::abs(middleOfTrack(across, 0.3f, 1.35f) - 0.804f) < 0.09f);

                auto tracks = (averageBetween(across, -0.95f, -0.65f)
                               + averageBetween(across, 0.65f, 0.95f))
                              * 0.5f;
                auto between = averageBetween(across, -0.15f, 0.15f);
                auto outside = averageBetween(across, 3.f, 4.5f);

                std::printf("Lane at %.1f degrees: tracks %.3f, between %.3f\n",
                            degrees,
                            tracks,
                            between);

                check(tracks < 0.75f);
                check(tracks > 0.35f);
                check(tracks < between - 0.1f);
                check(std::abs(outside - 1.f) < 0.02f);
            }
        });

auto tReference = test("RoadWear/plainRoadIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.0009f;
        constexpr auto road = RoadWearReference::Road {11.f / 15.f, 6.f / 15.f};
        auto view = RoadWearView {evenRoad(0xb6)};
        auto numCompared = 0;
        auto numClose = 0;
        auto sum = Vec3 {};
        auto expectedSum = Vec3 {};
        auto roughness = 0.f;

        for (auto line = 0; line < 60; ++line)
        {
            auto x = 40.f + 3.1f * (float) line;
            auto z = 30.f + 4.3f * (float) line;
            auto [first, row] = onGrid(x, z);
            auto [last, lastRow] = onGrid(x + 0.5f, z);

            if (RoadWearReference::hasCutNear(first, row)
                || RoadWearReference::hasCutNear(last, lastRow))
                continue;

            auto texels = view.along({x, 0.f, z}, {1.f, 0.f, 0.f}, pixel);

            for (auto index = 0; index < numTexels; ++index)
            {
                auto at = onGrid((double) x + (double) pixel * index, z);
                auto expected = RoadWearReference::colourAt(at.x, at.y, road);
                auto& drawn = texels[index].colour;

                ++numCompared;
                sum += drawn;
                roughness += texels[index].alpha;
                expectedSum += expected;

                if (std::abs(drawn.y / expected.y - 1.f) < 0.1f)
                    ++numClose;
            }
        }

        check(std::abs(roughness / (float) numCompared - 0.789f) < 0.05f);
        check(numCompared > 5000);
        check(numClose > numCompared * 9 / 10);
        check(std::abs(sum.x / expectedSum.x - 1.f) < 0.02f);
        check(std::abs(sum.y / expectedSum.y - 1.f) < 0.02f);
        check(std::abs(sum.z / expectedSum.z - 1.f) < 0.02f);
    });

auto tAverage = test("RoadWear/averageStaysNearTheOriginalsFromAnyDistance") =
    whereThereIsAGpu(
        []
        {
            constexpr auto numPlaces = 20000;
            auto view = RoadWearView {};
            auto expected = Vec3 {};

            for (auto place = 0; place < numPlaces; ++place)
                expected +=
                    RoadWearReference::colourAt(std::fmod(place * 7.317, 311.0),
                                                std::fmod(place * 3.943, 307.0),
                                                {8.f / 15.f, 8.f / 15.f});

            expected = expected * (1.f / numPlaces);

            for (auto pixel: {0.01f, 0.05f, 0.2f, 0.6f, 2.f})
            {
                auto drawn = averageOfRoad(view, pixel, 40);
                check(std::abs(drawn.x / expected.x - 1.f) < 0.1f);
                check(std::abs(drawn.y / expected.y - 1.f) < 0.1f);
                check(std::abs(drawn.z / expected.z - 1.f) < 0.1f);
            }
        });

auto tBlocks = test("RoadWear/oldRoadsArePalerWithoutASeam") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.1f;
        constexpr auto lastNewColumn = 15;
        constexpr auto east = Vec3 {1.f, 0.f, 0.f};
        auto map = evenRoad(0xf8);

        for (auto row = 0; row < pointsPerSide; ++row)
            for (auto column = 0; column <= lastNewColumn; ++column)
                map.setAgeAndWear(column, row, 0x08);

        auto blocks = RoadWearView {map};
        auto fresh = RoadWearView {evenRoad(0x08)};
        auto old = RoadWearView {evenRoad(0xf8)};

        // The points 15 and 16 lie at 150 and 160 m, on both sides of a change of
        // tile, and the line runs from 130 to 181 m.
        auto start = Vec3 {130.f, 0.f, 77.f};
        auto drawn = blocks.along(start, east, pixel);
        auto dark = fresh.along(start, east, pixel);
        auto pale = old.along(start, east, pixel);
        auto shareAt = [&](int texel)
        {
            return (drawn[texel].colour.y - dark[texel].colour.y)
                   / (pale[texel].colour.y - dark[texel].colour.y);
        };

        check(averageOf(pale).y > 1.25f * averageOf(dark).y);
        check(std::abs(shareAt(50)) < 0.01f);
        check(std::abs(shareAt(400) - 1.f) < 0.01f);

        for (auto texel = 1; texel < numTexels; ++texel)
            check(std::abs(shareAt(texel) - shareAt(texel - 1)) < 0.02f);
    });

auto tCalm = test("RoadWear/nothingShimmersFrom100MetresUp") = whereThereIsAGpu(
    []
    {
        auto lane = laneTowards(3.6f);
        auto view = RoadWearView {roadWith(lane)};

        for (auto pixel: {0.14f, 0.3f, 1.f})
        {
            auto start = Vec3 {160.3f - pixel * numTexels / 2, 0.f, 171.f};
            auto before = view.along(start, {1.f, 0.f, 0.f}, pixel);
            auto after = view.along(start + Vec3 {pixel * 0.1f, 0.f, pixel * 0.1f},
                                    {1.f, 0.f, 0.f},
                                    pixel);
            auto sum = 0.f;
            auto most = 0.f;

            for (auto index = 0; index < numTexels; ++index)
            {
                auto change =
                    std::abs(after[index].colour.y / before[index].colour.y - 1.f);
                sum += change;
                most = std::max(most, change);
            }

            std::printf("%.2f m to a pixel: a tenth of one changes %.4f, at most "
                        "%.4f\n",
                        pixel,
                        sum / numTexels,
                        most);

            // The edge of a tarred crack can change by its darkness over a pixel.
            check(sum / numTexels < 0.02f);
            check(most < 0.2f);
        }
    });

auto tOthers = test("RoadWear/leavesOtherGroundAsItWas") = whereThereIsAGpu(
    []
    {
        auto lane = laneTowards(0.f);
        auto worn = RoadWearView {roadWith(lane)};
        auto plain = RoadWearView {};

        for (auto cover: {GroundCover::Flags,
                          GroundCover::Land,
                          GroundCover::Park,
                          GroundCover::Curb,
                          GroundCover::KerbTopAlongX,
                          GroundCover::Cobbles,
                          GroundCover::None})
        {
            auto start = lane.centre - Vec3 {2.5f, 0.f, 0.f};
            auto expected = plain.along(start, {1.f, 0.f, 0.f}, 0.01f, cover);
            auto drawn = worn.along(start, {1.f, 0.f, 0.f}, 0.01f, cover);

            for (auto index = 0; index < numTexels; ++index)
            {
                check(drawn[index].colour == expected[index].colour);
                check(drawn[index].alpha == expected[index].alpha);
            }
        }
    });

auto tCells = test("RoadWear/mapsKeepBlocksOnlyWhereThereAreLanes") = []
{
    auto map = evenRoad();
    auto emptyBytes = map.gpuBytes();
    auto lane = LaneCell::passing(0.f, -1.f, 1.25f, 7);

    map.setLane(-1, 4, lane);
    map.setLane(4, 100000, lane);
    check(map.gpuBytes() == emptyBytes);

    map.setLane(5, 9, lane);
    map.setLane(6, 10, lane);
    check(map.gpuBytes() == emptyBytes + 64);

    map.setLane(8, 10, lane);
    check(map.gpuBytes() == emptyBytes + 128);
};
} // namespace RoadWearTests
