#include "Offscreen.h"

#include <blendiny/Render/GroundCover.h>
#include <blendiny/Render/GroundNoise.h>

#include <array>
#include <cmath>

namespace GroundPatternsTests
{
using namespace nano;
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
const auto grey = Color::fromRGB(0x808080);

// Everything the patterns are laid on.
constexpr auto surfaces = std::array {GroundCover::Asphalt,
                                      GroundCover::Flags,
                                      GroundCover::Land,
                                      GroundCover::Park,
                                      GroundCover::Trail,
                                      GroundCover::Stone,
                                      GroundCover::Water,
                                      GroundCover::Playing,
                                      GroundCover::Turf,
                                      GroundCover::Sand,
                                      GroundCover::Rail,
                                      GroundCover::Curb,
                                      GroundCover::Cobbles};

Light evenLight()
{
    return withoutAir(mattDaylight());
}

Mesh groundOf(const Color& colour)
{
    constexpr auto reach = 3000.f;
    auto mesh = Mesh {};
    auto addCorner = [&](float x, float z)
    { return mesh.addVertex({x, 0.f, z}, upwards, colour); };

    auto northWest = addCorner(-reach, -reach);
    auto southWest = addCorner(-reach, reach);
    auto southEast = addCorner(reach, reach);
    auto northEast = addCorner(reach, -reach);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
    return mesh;
}

Image groundFromAbove(int samples, const Color& colour, const Vec3& eye)
{
    auto view = OffscreenView {samples};
    view.renderer.add(groundOf(colour));

    auto light = evenLight();
    light.eye = eye;
    view.renderer.setLight(light);
    return view.imageLooking(downwards, eye, north);
}

struct Brightness
{
    float mean = 0.f;
    float spread = 0.f;
};

Brightness brightnessOf(const Image& image)
{
    auto sum = 0.f;
    auto sumOfSquares = 0.f;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
        {
            auto value = image.at(x, y).g;
            sum += value;
            sumOfSquares += value * value;
        }

    constexpr auto numPixels = (float) (imageSize * imageSize);
    auto mean = sum / numPixels;
    return {mean, std::sqrt(std::max(sumOfSquares / numPixels - mean * mean, 0.f))};
}

float averageFrom(int samples, const Color& colour, float height)
{
    constexpr auto numPlaces = 6;
    auto sum = 0.f;

    for (auto place = 0; place < numPlaces; ++place)
    {
        auto eye = Vec3 {(float) place * 67.f, height, (float) place * 31.f};
        sum += brightnessOf(groundFromAbove(samples, colour, eye)).mean;
    }

    return sum / numPlaces;
}

float largestChange(const Image& before, const Image& after)
{
    auto largest = 0.f;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
            largest =
                std::max(largest, std::abs(before.at(x, y).g - after.at(x, y).g));

    return largest;
}
} // namespace

auto tNoise = test("GroundPatterns/noiseIsTheOriginals") = []
{
    auto bytes = groundNoiseBytes();
    auto expected = eacp::Vector<std::uint8_t> {
        146, 130, 54, 125, 168, 167, 221, 119, 18, 98, 188, 6, 81, 227, 149, 254};

    check(bytes.size() == 256 * 256 * 4);
    bytes.resize(expected.size());
    check(bytes == expected);
};

auto tGutter = test("GroundPatterns/gutterCoverSpansItsWidth") = []
{
    check(covered(grey, GroundCover::None).a == 1.f);
    check(std::lround(gutterAt(grey, 0.f).a * 255.f) == 100);
    check(std::lround(gutterAt(grey, gutterWidth).a * 255.f) == 200);
};

auto tAverage = test("GroundPatterns/surfacesKeepTheirAverageColour") = onGpu(
    [](OffscreenView& view)
    {
        auto samples = view.scene.sampleCount();

        for (auto height: {4.f, 25.f, 400.f})
        {
            auto plain = averageFrom(samples, grey, height);

            for (auto surface: surfaces)
            {
                auto patterned =
                    averageFrom(samples, covered(grey, surface), height);
                auto ages = surface == GroundCover::Asphalt;
                check(std::abs(patterned / plain - 1.f) < (ages ? 0.1f : 0.03f));
            }
        }
    });

auto tVisible = test("GroundPatterns/slabsShowUpClose") = onGpu(
    [](OffscreenView& view)
    {
        auto samples = view.scene.sampleCount();
        auto eye = Vec3 {20.f, 4.f, 30.f};
        auto spreadOf = [&](GroundCover cover)
        {
            return brightnessOf(groundFromAbove(samples, covered(grey, cover), eye))
                .spread;
        };

        check(spreadOf(GroundCover::None) < 0.005f);
        check(spreadOf(GroundCover::Flags) > 0.02f);
        check(spreadOf(GroundCover::Land) > 0.01f);
    });

auto tCalm = test("GroundPatterns/nothingShimmersFromAfar") = onGpu(
    [](OffscreenView& view)
    {
        auto samples = view.scene.sampleCount();

        for (auto surface: surfaces)
        {
            auto colour = covered(grey, surface);
            auto before = groundFromAbove(samples, colour, {20.f, 400.f, 30.f});
            auto after = groundFromAbove(samples, colour, {20.05f, 400.f, 30.05f});
            check(largestChange(before, after) < 0.01f);
        }
    });
} // namespace GroundPatternsTests
