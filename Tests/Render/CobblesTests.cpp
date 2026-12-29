#include "CobblesReference.h"
#include "FloatView.h"
#include "Offscreen.h"

#include <blendiny/Render/Cobbles.h>
#include <blendiny/Render/GroundCover.h>
#include <blendiny/Render/SohoStone.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace CobblesTests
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

struct CobblesShader final : EACPModels::Blocks::ComposedProgram
{
    CobblesShader() { compile(); }

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, start, stepRight, stepDown)
        cobbles.visit(visitor);
        groundScans.visit(visitor);
    }

    void define() override
    {
        using namespace eacp::GPU;
        using EACPModels::Blocks::FullscreenCornerVertex;

        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto pixel = fragmentCoordinate().xy() - 0.5f;
        auto fromStart = stepRight * pixel.x() + stepDown * pixel.y();
        auto bare = GroundFinish {
            start * 0.f, start * 0.f, start.x() * 0.f, start.x() * 0.f};
        auto cover = start.x() * 0.f + (float) GroundCover::Cobbles / 255.f;
        auto finish = cobbles.laidOver(
            *this, bare, cover, start + fromStart, fromStart, groundScans);

        setFragment(float4(finish.albedo, finish.unitNormal.y()));
    }

    eacp::GPU::Uniform<eacp::GPU::Float3> start;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepRight;
    eacp::GPU::Uniform<eacp::GPU::Float3> stepDown;
    Cobbles cobbles;
    GroundScans groundScans;
};

struct CobblesView
{
    CobblesView()
    {
        view.shader.cobbles.show(textures);
        view.shader.groundScans.show(textures);
    }

    // Square pixels, side by side in the direction of `step`.
    eacp::Vector<FloatTexel> along(const Vec3& start, const Vec3& step)
    {
        view.shader.start = start;
        view.shader.stepRight = step;
        view.shader.stepDown = Vec3 {-step.z, 0.f, step.x};
        return view.texels();
    }

    GroundTextures textures {scans()};
    FloatView<CobblesShader> view {numTexels};
};

float meanGreenOf(const eacp::Vector<FloatTexel>& texels)
{
    auto sum = 0.f;

    for (auto& texel: texels)
        sum += texel.colour.y;

    return sum / (float) texels.size();
}

struct Spread
{
    void add(double value)
    {
        ++count;
        sum += value;
        sumOfSquares += value * value;
    }

    double mean() const { return sum / count; }

    double deviation() const
    {
        return std::sqrt(std::max(sumOfSquares / count - mean() * mean(), 0.0));
    }

    int count = 0;
    double sum = 0.0;
    double sumOfSquares = 0.0;
};

bool isAwayFromCrossings(float z)
{
    constexpr auto reachOfAsphalt = 1.6f;

    return std::ranges::none_of(
        sohoEastWestRoads,
        [&](const SohoRoad& road)
        { return std::abs(z - road.centre) < road.halfWidth + reachOfAsphalt; });
}

Mesh roadOf(const Color& colour)
{
    constexpr auto reach = 30.f;
    auto mesh = Mesh {};
    auto addCorner = [&](float x, float z)
    { return mesh.addVertex({x, 0.f, z}, upwards, colour); };

    auto northWest = addCorner(-cobbledRoadHalfWidth, -reach);
    auto southWest = addCorner(-cobbledRoadHalfWidth, reach);
    auto southEast = addCorner(cobbledRoadHalfWidth, reach);
    auto northEast = addCorner(cobbledRoadHalfWidth, -reach);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
    return mesh;
}

bool isSamePicture(const Image& a, const Image& b)
{
    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            if (a.at(x, y).toARGB() != b.at(x, y).toARGB())
                return false;

    return true;
}
} // namespace

auto tCobblesMean = test("Cobbles/averageColourIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto numLines = 48;
        constexpr auto step = 2.f * cobbledRoadHalfWidth / numTexels;

        auto view = CobblesView {};
        auto drawn = std::array<Spread, 3> {};
        auto expected = std::array<Spread, 3> {};

        for (auto line = 0; line < numLines; ++line)
        {
            auto start = Vec3 {
                step * 0.5f - cobbledRoadHalfWidth, 0.f, -3.17f * (float) line};
            auto texels = view.along(start, {step, 0.f, 0.f});

            for (auto index = 0; index < numTexels; ++index)
            {
                auto colour = texels[index].colour;
                auto original = expectedCobbles(
                    scans(), start.x + step * (float) index, start.z);

                drawn[0].add(colour.x);
                drawn[1].add(colour.y);
                drawn[2].add(colour.z);
                expected[0].add(original.x);
                expected[1].add(original.y);
                expected[2].add(original.z);
            }
        }

        for (auto channel = std::size_t {}; channel < 3; ++channel)
            check(std::abs(drawn[channel].mean() / expected[channel].mean() - 1.0)
                  < 0.05);
    });

auto tCobblesPlaces = test("Cobbles/everyStoneLiesWhereTheOriginalsDo") =
    whereThereIsAGpu(
        []
        {
            constexpr auto step = 0.003f;
            auto view = CobblesView {};

            for (auto x: {-4.3f, -1.1f, 0.4f, 2.8f})
                for (auto z: {-73.2f, -20.4f, 0.8f})
                {
                    auto start = Vec3 {x, 0.f, z};
                    auto texels = view.along(start, {step, 0.f, 0.f});
                    auto drawn = Spread {};
                    auto expected = Spread {};
                    auto product = Spread {};

                    for (auto index = 0; index < numTexels; ++index)
                    {
                        auto original =
                            expectedCobbles(scans(), x + step * (float) index, z).y;
                        auto green = texels[index].colour.y;

                        drawn.add(green);
                        expected.add(original);
                        product.add(green * original);
                    }

                    auto correlation =
                        (product.mean() - drawn.mean() * expected.mean())
                        / (drawn.deviation() * expected.deviation());
                    check(correlation > 0.9);
                }
        });

auto tAsphaltCuts = test("Cobbles/asphaltPatchesLieWhereTheOriginalsDo") =
    whereThereIsAGpu(
        []
        {
            enum class Spot
            {
                Inside,
                AtTheEdge,
                Outside
            };

            struct Line
            {
                // Its middle.
                float x = 0.f;
                float z = 0.f;

                Spot spot = Spot::Inside;
            };

            constexpr auto step = 0.0006f;
            constexpr auto halfLength = step * numTexels / 2.f;
            const auto lines = std::array {Line {0.45f, -39.1f, Spot::Inside},
                                           Line {-1.5f, -110.6f, Spot::Inside},
                                           Line {2.08f, -62.2f, Spot::Inside},
                                           Line {-0.47f, -86.94f, Spot::Inside},
                                           Line {1.255f, -76.44f, Spot::Inside},
                                           Line {1.f, -148.2f, Spot::Inside},
                                           Line {1.81f, -39.1f, Spot::AtTheEdge},
                                           Line {1.62f, -62.2f, Spot::AtTheEdge},
                                           Line {0.705f, -76.44f, Spot::AtTheEdge},
                                           Line {2.4f, -39.1f, Spot::Outside},
                                           Line {1.f, -62.2f, Spot::Outside},
                                           Line {2.4f, -76.44f, Spot::Outside}};

            auto view = CobblesView {};

            for (auto& line: lines)
            {
                auto start = line.x - halfLength;
                auto texels = view.along({start, 0.f, line.z}, {step, 0.f, 0.f});
                auto drawn = Spread {};
                auto expected = Spread {};
                auto share = Spread {};

                for (auto index = 0; index < numTexels; ++index)
                {
                    auto x = start + step * (float) index;
                    drawn.add(texels[index].colour.y);
                    expected.add(expectedCobbles(scans(), x, line.z).y);
                    share.add(expectedAsphaltShare(scans(), x, line.z));
                }

                std::printf("Patch at %.2f, %.2f: asphalt %.3f, green %.4f, "
                            "expected %.4f\n",
                            line.x,
                            line.z,
                            share.mean(),
                            drawn.mean(),
                            expected.mean());

                check(line.spot != Spot::Inside || share.mean() > 0.95);
                check(line.spot != Spot::Outside || share.mean() < 0.3);
                check(line.spot != Spot::AtTheEdge
                      || (share.mean() > 0.2 && share.mean() < 0.8));
                check(std::abs(drawn.mean() / expected.mean() - 1.0) < 0.06);
            }
        });

auto tCobblesCourses = test("Cobbles/coursesRunAcrossTheRoad") = whereThereIsAGpu(
    []
    {
        constexpr auto numLines = 96;
        constexpr auto step = 0.006f;
        constexpr auto spacing = 0.023f;

        auto view = CobblesView {};
        auto acrossTheRoad = Spread {};
        auto alongTheRoad = Spread {};

        for (auto line = 0; line < numLines; ++line)
        {
            auto shift = spacing * (float) line;
            acrossTheRoad.add(meanGreenOf(
                view.along({-1.5f, 0.f, -60.f - shift}, {step, 0.f, 0.f})));
            alongTheRoad.add(meanGreenOf(
                view.along({-1.5f + shift, 0.f, -60.f}, {0.f, 0.f, -step})));
        }

        check(acrossTheRoad.deviation() > 1.5 * alongTheRoad.deviation());
    });

auto tCobblesFade = test("Cobbles/fadeWithDistanceWithoutShimmer") =
    whereThereIsAGpu(
        []
        {
            static constexpr auto startZ = 200.f;
            auto view = CobblesView {};

            auto lineWith = [&](float pixel, float shift)
            {
                constexpr auto besideEveryCut = -3.2f;
                return view.along({besideEveryCut, 0.f, startZ + shift},
                                  {0.f, 0.f, -pixel});
            };

            auto isStoneAt = [&](float pixel, int index)
            { return isAwayFromCrossings(startZ - pixel * (float) index); };

            auto spreadOf = [&](float pixel)
            {
                auto texels = lineWith(pixel, 0.f);
                auto spread = Spread {};

                for (auto index = 0; index < numTexels; ++index)
                    if (isStoneAt(pixel, index))
                        spread.add(texels[index].colour.y);

                return spread.deviation() / spread.mean();
            };

            check(spreadOf(0.01f) > 0.3);
            check(spreadOf(0.3f) < 0.6 * spreadOf(0.01f));
            check(spreadOf(1.5f) < 0.1);

            constexpr auto farPixel = 1.5f;
            auto before = lineWith(farPixel, 0.f);
            auto after = lineWith(farPixel, 0.05f);
            auto largest = 0.f;

            for (auto index = 0; index < numTexels; ++index)
                if (isStoneAt(farPixel, index))
                    largest = std::max(
                        largest,
                        std::abs(before[index].colour.y / after[index].colour.y
                                 - 1.f));

            check(largest < 0.02f);
        });

auto tAsphaltFade = test("Cobbles/farAsphaltPatchesKeepTheirShareAndDoNotShimmer") =
    whereThereIsAGpu(
        []
        {
            static constexpr auto length = 18.f;
            auto view = CobblesView {};

            for (auto cut: {Vec3 {0.45f, 0.f, -39.1f},
                            Vec3 {2.08f, 0.f, -62.2f},
                            Vec3 {-1.5f, 0.f, -110.6f}})
            {
                auto meanWith = [&](float pixel, float shift)
                {
                    auto texels = view.along(
                        {cut.x, 0.f, cut.z + (length - pixel) / 2.f + shift},
                        {0.f, 0.f, -pixel});
                    auto spread = Spread {};

                    for (auto index = 0; index < (int) std::lround(length / pixel);
                         ++index)
                        spread.add(texels[index].colour.y);

                    return spread.mean();
                };

                auto greensWith = [&](float pixel, float shift)
                { return view.along({cut.x, 0.f, shift}, {0.f, 0.f, -pixel}); };

                constexpr auto farPixel = 1.5f;
                auto before = greensWith(farPixel, 0.f);
                auto after = greensWith(farPixel, 0.05f);
                auto largest = 0.f;

                for (auto index = 0; index < 90; ++index)
                    if (isAwayFromCrossings(-farPixel * (float) index))
                        largest = std::max(
                            largest,
                            std::abs(before[index].colour.y / after[index].colour.y
                                     - 1.f));

                // Pixels as narrow as the cut, so that only its length is lost.
                auto closeMean = meanWith(0.0375f, 0.f);
                auto farMean = meanWith(0.45f, 0.f);

                std::printf("Cut at %.2f, %.2f: mean %.4f, from afar %.4f, "
                            "shifted by 5 cm at most %.4f\n",
                            cut.x,
                            cut.z,
                            closeMean,
                            farMean,
                            largest);
                check(std::abs(farMean / closeMean - 1.0) < 0.08);
                check(largest < 0.04f);
            }
        });

auto tCobblesOnly = test("Cobbles/onlyScannedCoversChangeOnceTheTexturesAreThere") =
    onGpu(
        [](OffscreenView& view)
        {
            const auto grey = Color::fromRGB(0x808080);
            static constexpr auto eye = Vec3 {0.f, 4.f, 0.f};
            auto textures = GroundTextures {scans()};

            auto changes = [&](GroundCover cover)
            {
                auto road = OffscreenView {view.scene.sampleCount()};
                road.renderer.add(roadOf(covered(grey, cover)));

                auto before = road.imageLooking(downwards, eye, north);
                check(before.at(middle, middle).g > 0.1f);

                road.renderer.setGroundTextures(textures);
                return !isSamePicture(before,
                                      road.imageLooking(downwards, eye, north));
            };

            for (auto cover: {GroundCover::Cobbles,
                              GroundCover::Asphalt,
                              GroundCover::Flags,
                              GroundCover::Land,
                              GroundCover::Curb,
                              GroundCover::KerbTopAlongX,
                              GroundCover::KerbTopAlongZ,
                              GroundCover::GutterAtKerb,
                              GroundCover::GutterAtFarSide,
                              GroundCover::Park,
                              GroundCover::Turf})
                check(changes(cover));

            for (auto cover: {GroundCover::Trail,
                              GroundCover::Stone,
                              GroundCover::Water,
                              GroundCover::Playing,
                              GroundCover::Sand,
                              GroundCover::Rail,
                              GroundCover::None})
                check(!changes(cover));
        });
} // namespace CobblesTests
