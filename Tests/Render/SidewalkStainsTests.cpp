#include "GroundPatternShader.h"
#include "SidewalkReference.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace SidewalkStainsTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto numPixels = 512;
constexpr auto concrete = Vec3 {0.216f, 0.202f, 0.188f};

struct GridPlace
{
    double x = 0.0;
    double y = 0.0;
};

Vec3 worldOf(const GridPlace& place)
{
    return {(float) (0.998027 * place.x + 0.062791 * place.y),
            0.f,
            (float) (0.998027 * place.y - 0.062791 * place.x)};
}

int slabAt(double metres)
{
    return (int) std::floor(metres / 1.524);
}

// Pieces of gum, dark and pale, in old and in fresh slabs.
constexpr auto gumPlaces = std::array {GridPlace {10.608, -49.461},
                                       GridPlace {-18.121, 37.418},
                                       GridPlace {-68.541, -37.169},
                                       GridPlace {21.425, -5.998},
                                       GridPlace {-20.217, 46.456},
                                       GridPlace {51.789, 9.53},
                                       GridPlace {15.606, 7.647}};

struct SidewalkView
{
    // Along the street grid's x, which the pixels are square to.
    eacp::Vector<FloatTexel> along(const GridPlace& start, float pixel)
    {
        view.shader.lookAlong(worldOf(start), {0.998027f, 0.f, -0.062791f}, pixel);
        view.shader.albedo = concrete;
        view.shader.cover = (float) GroundCover::Flags;
        return view.texels();
    }

    FloatView<GroundPatternShader> view {numPixels};
};

struct Comparison
{
    void add(const eacp::Vector<FloatTexel>& drawn,
             const GridPlace& start,
             double pixel)
    {
        for (auto index = 0; index < numPixels; ++index)
        {
            auto expected =
                SidewalkReference::concreteAt(start.x + pixel * index, start.y);
            auto colour = expected.colourWith(concrete);
            auto& texel = drawn[index];

            auto isClose = std::abs(texel.colour.x - colour.x) < 0.012f
                           && std::abs(texel.colour.y - colour.y) < 0.012f
                           && std::abs(texel.colour.z - colour.z) < 0.012f
                           && std::abs(texel.alpha + expected.smoothness) < 0.02f;

            ++numCompared;
            numClose += isClose ? 1 : 0;
            sum += texel.colour.y;
            expectedSum += colour.y;

            if (expected.gum > 0.5f)
            {
                ++numOnGum;
                numCloseOnGum += isClose ? 1 : 0;
            }

            if (expected.dirt > 0.1f)
            {
                ++numOnDirt;
                numCloseOnDirt += isClose ? 1 : 0;
            }
        }
    }

    void print(const char* name) const
    {
        std::printf("%s: %d of %d close, gum %d of %d, dirt %d of %d, sum %.4f\n",
                    name,
                    numClose,
                    numCompared,
                    numCloseOnGum,
                    numOnGum,
                    numCloseOnDirt,
                    numOnDirt,
                    sum / expectedSum);
    }

    int numCompared = 0;
    int numClose = 0;
    int numOnGum = 0;
    int numCloseOnGum = 0;
    int numOnDirt = 0;
    int numCloseOnDirt = 0;
    float sum = 0.f;
    float expectedSum = 0.f;
};
} // namespace

auto tGum = test("SidewalkStains/gumIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.0009f;
        auto view = SidewalkView {};
        auto comparison = Comparison {};

        for (auto [x, y]: gumPlaces)
        {
            auto start = GridPlace {x - pixel * numPixels / 2, y};
            comparison.add(view.along(start, pixel), start, pixel);
        }

        comparison.print("Gum");
        check(comparison.numOnGum > 150);
        check(comparison.numCloseOnGum > comparison.numOnGum * 9 / 10);
        check(comparison.numClose > comparison.numCompared * 9 / 10);
    });

auto tDirt = test("SidewalkStains/jointDirtIsTheOriginals") = whereThereIsAGpu(
    []
    {
        constexpr auto pixel = 0.0009f;
        constexpr auto pourSize = 4.572;
        auto view = SidewalkView {};
        auto comparison = Comparison {};

        for (auto line = 0; line < 40; ++line)
        {
            auto start =
                GridPlace {pourSize * (line % 7 - 3) - 0.21, -31.3 + 1.71 * line};
            comparison.add(view.along(start, pixel), start, pixel);
        }

        comparison.print("Dirt");
        check(comparison.numOnDirt > 1000);
        check(comparison.numCloseOnDirt > comparison.numOnDirt * 9 / 10);
        check(comparison.numClose > comparison.numCompared * 9 / 10);
        check(std::abs(comparison.sum / comparison.expectedSum - 1.f) < 0.02f);
    });

auto tCalm = test("SidewalkStains/gumFadesBeforeItShimmers") = whereThereIsAGpu(
    []
    {
        auto view = SidewalkView {};

        for (auto pixel: {0.05f, 0.12f, 0.24f})
        {
            auto start = GridPlace {-20.217 - pixel * numPixels / 2, 46.456};
            auto moved = GridPlace {start.x + pixel * 0.1, start.y + pixel * 0.1};
            auto before = view.along(start, pixel);
            auto after = view.along(moved, pixel);
            auto most = 0.f;
            auto sum = 0.f;

            for (auto index = 0; index < numPixels; ++index)
            {
                // Two slabs differ in brightness by more than any stain.
                if (slabAt(start.x + pixel * index)
                    != slabAt(moved.x + pixel * index))
                    continue;

                auto change =
                    std::abs(after[index].colour.y - before[index].colour.y)
                    / concrete.y;
                most = std::max(most, change);
                sum += change;
            }

            std::printf("%.2f m to a pixel: a tenth of one changes %.4f, at most "
                        "%.4f\n",
                        pixel,
                        sum / numPixels,
                        most);
            check(sum / numPixels < 0.02f);
            check(most < 0.2f);
        }
    });
} // namespace SidewalkStainsTests
