#include "Offscreen.h"

#include <blendiny/Render/RoadPaintRenderer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

using namespace nano;

namespace RoadPaintRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
// As far from the origin as the ends of the city.
constexpr auto place = Vec3 {5000.f, 0.f, -8000.f};

struct Stroke
{
    Vec3 centre;
    float length = 1.f;
    float width = 1.f;
    Color colour = Color::white();
};

// Its length runs north, in several strokes where one cannot reach.
void addStroke(RoadPaintMesh& mesh, const Stroke& stroke)
{
    auto numParts = (int) std::ceil(stroke.length / (2.f * roadPaintReach));
    auto partLength = stroke.length / (float) numParts;
    auto halfLength = partLength / 2.f;
    auto halfWidth = stroke.width / 2.f;
    auto height = stroke.centre.y;
    auto& colour = stroke.colour;

    for (auto part = 0; part < numParts; ++part)
    {
        auto along = ((float) part + 0.5f) * partLength - stroke.length / 2.f;

        mesh.add({.centre = stroke.centre + north * along,
                  .direction = {0.f, -1.f},
                  .length = partLength,
                  .width = stroke.width,
                  .colour = eacp::GPU::UNorm8x4::fromFloats(
                      colour.r, colour.g, colour.b, 1.f)},
                 upwards,
                 {{{-halfLength, -halfWidth, height},
                   {halfLength, -halfWidth, height},
                   {halfLength, halfWidth, height},
                   {-halfLength, halfWidth, height}}});
    }
}

RoadPaintMesh meshOf(const Stroke& stroke)
{
    auto mesh = RoadPaintMesh {};
    addStroke(mesh, stroke);
    return mesh;
}

struct PaintedView final : eacp::GPU::GPUView
{
    explicit PaintedView(int samples)
        : ground(samples)
        , paint(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        auto light = lightAt(place, 0.f);
        light.fogDensity = 0.f;
        light.highlightStrength = 0.f;
        ground.setLight(light);
        paint.setLight(light);
    }

    void addGround()
    {
        constexpr auto halfSize = 4000.f;
        ground.add(boxAt(place - upwards * halfSize, halfSize, Color::black()));
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, {});
            ground.draw(pass, viewProjection);
            paint.draw(
                pass, viewProjection, eye, {(float) imageSize, (float) imageSize});
        }

        scene.present(frame);
    }

    Image imageFrom(const Vec3& newEye, const Vec3& target, const Vec3& up = upwards)
    {
        constexpr auto nearDistance = 0.09f;

        eye = newEye;
        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, target, up);

        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    MeshRenderer ground;
    RoadPaintRenderer paint;
    SceneTarget scene;
    float fieldOfView = std::numbers::pi_v<float> / 3.f;
    Vec3 eye;
    Mat4 viewProjection;
};

std::function<void()> onRoad(void (*body)(PaintedView&))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
        {
            auto view = PaintedView {samples};
            view.addGround();
            body(view);
        }
    };
}

float brightnessOfRow(const Image& image, int row)
{
    auto sum = 0.f;

    for (auto column = 0; column < imageSize; ++column)
        sum += image.at(column, row).g;

    return sum;
}

constexpr auto closeUnderTheRoad = Vec3 {0.f, -0.0015f, 0.f};
} // namespace

auto tPaintWins = test("RoadPaintRenderer/theRoadNeverShowsThroughPaint") = onRoad(
    [](PaintedView& view)
    {
        view.paint.add(meshOf({.centre = place + closeUnderTheRoad + north * 1000.f,
                               .length = 2000.f,
                               .width = 100.f}));

        struct Sight
        {
            float height = 0.f;
            float distance = 0.f;
        };

        for (auto [height, distance]: {Sight {1.7f, 5.f},
                                       Sight {1.7f, 40.f},
                                       Sight {60.f, 60.f},
                                       Sight {60.f, 700.f},
                                       Sight {300.f, 300.f},
                                       Sight {300.f, 900.f}})
        {
            auto image =
                view.imageFrom(place + upwards * height, place + north * distance);

            for (auto column = middle - 1; column <= middle + 1; ++column)
                for (auto row = middle - 1; row <= middle + 1; ++row)
                    check(image.at(column, row).g > 0.5f);
        }
    });

auto tPaintOrderKept = test("RoadPaintRenderer/laterPaintCoversEarlierPaint") =
    onRoad(
        [](PaintedView& view)
        {
            auto mesh = meshOf({place, 20.f, 20.f, Color::red()});
            addStroke(mesh, {place + closeUnderTheRoad, 20.f, 20.f, Color::green()});
            view.paint.add(mesh);

            auto image = view.imageFrom(place + upwards * 10.f, place, north);
            auto pixel = image.at(middle, middle);
            check(pixel.g > 1.2f * pixel.r);
        });

auto tPaintHidden = test("RoadPaintRenderer/aKerbHidesThePaintBehindIt") = onRoad(
    [](PaintedView& view)
    {
        constexpr auto halfKerb = 0.07f;
        view.fieldOfView = 0.03f;

        view.paint.add(
            meshOf({.centre = place + north * 20.4f, .length = 0.8f, .width = 9.f}));

        auto eye = place + upwards * 1.7f;
        auto target = place + north * 20.4f;
        check(view.imageFrom(eye, target).at(middle, middle).g > 0.05f);

        for (auto column = -20; column <= 20; ++column)
            view.ground.add(boxAt(target + south * (0.4f + halfKerb)
                                      + upwards * halfKerb
                                      + west * ((float) column * 2.f * halfKerb),
                                  halfKerb,
                                  Color::black()));

        check(view.imageFrom(eye, target).at(middle, middle).g < 0.05f);
    });

auto tPaintSide = test("RoadPaintRenderer/paintIsNotMirrored") = onRoad(
    [](PaintedView& view)
    {
        constexpr auto east = Vec3 {1.f, 0.f, 0.f};
        view.paint.add(meshOf({place + east * 3.f, 4.f, 4.f}));

        auto image = view.imageFrom(place + upwards * 10.f, place, north);
        check(image.at(middle + 16, middle).g > 0.5f);
        check(image.at(middle - 16, middle).g < 0.05f);
    });

std::uint8_t symbolPixel(RoadPaintSymbol symbol, float rightwards, float downwards)
{
    static const auto images = roadPaintSymbolImages();
    auto pixelAt = [](float share)
    {
        return std::clamp(
            (int) (share * roadPaintSymbolPixels), 0, roadPaintSymbolPixels - 1);
    };

    return images[((int) symbol * roadPaintSymbolPixels + pixelAt(downwards))
                      * roadPaintSymbolPixels
                  + pixelAt(rightwards)];
}

auto tSymbolImages =
    test("RoadPaintSymbols/readFromLeftToRightWithTheArrowAhead") = []
{
    using enum RoadPaintSymbol;

    for (auto place: {0.02f, 0.5f, 0.98f})
        check(symbolPixel(None, place, place) == 255);

    // The point of the arrow, and the bicycle's wheels nearer the driver.
    check(symbolPixel(BikeAndArrow, 0.5f, 0.1f) == 255);
    check(symbolPixel(BikeAndArrow, 0.1f, 0.1f) == 0);

    for (auto symbol: {BikeAndArrow, BikeAndChevrons})
        for (auto wheel: {60.f, 196.f})
            check(symbolPixel(symbol, wheel / 256.f, (185.f + 42.f) / 256.f) == 255);

    // The L of ONLY has its foot on the right of its stem.
    constexpr auto letterL = 128.f + 31.f;
    constexpr auto halfLetter = 16.f;
    constexpr auto middleOfOnly = 64.f / 256.f;
    constexpr auto footOfOnly = 104.f / 256.f;

    auto busOnlyAt = [](float column, float row)
    { return symbolPixel(BusOnly, column / 256.f, row); };

    check(busOnlyAt(letterL - halfLetter, middleOfOnly) == 255);
    check(busOnlyAt(letterL + halfLetter, middleOfOnly) == 0);
    check(busOnlyAt(letterL + halfLetter, footOfOnly) == 255);

    // BUS has three letters, so nothing lies below the ends of ONLY.
    check(busOnlyAt(18.f, middleOfOnly) == 255);
    check(busOnlyAt(18.f, 186.f / 256.f) == 0);
};

// Nothing where an edge of the lettering is closer than a pixel of the test's image.
std::optional<bool> isPaintAround(float rightwards, float downwards)
{
    constexpr auto reach = 0.023f;

    auto isPaintAt = [&](float right, float down)
    {
        return symbolPixel(
                   RoadPaintSymbol::BusOnly, rightwards + right, downwards + down)
               > 127;
    };

    auto isPaint = isPaintAt(0.f, 0.f);

    for (auto right: {-reach, 0.f, reach})
        for (auto down: {-reach, 0.f, reach})
            if (isPaintAt(right, down) != isPaint)
                return {};

    return isPaint;
}

auto tSymbolDrawn = test("RoadPaintRenderer/symbolsReadCorrectlyToTheDriver") =
    onRoad(
        [](PaintedView& view)
        {
            constexpr auto size = 8.f;
            constexpr auto pixelsPerMetre = 5.5426f;
            constexpr auto east = Vec3 {1.f, 0.f, 0.f};
            constexpr auto numSteps = 24;

            auto addSymbol = [&](const Vec3& centre, eacp::Maths::Vec2 direction)
            {
                constexpr auto half = size / 2.f;
                auto mesh = RoadPaintMesh {};
                mesh.add(
                    {.centre = centre,
                     .direction = direction,
                     .length = size,
                     .width = size,
                     .colour = eacp::GPU::UNorm8x4::fromFloats(1.f, 1.f, 1.f, 1.f),
                     .symbol = RoadPaintSymbol::BusOnly},
                    upwards,
                    {{{-half, -half, centre.y},
                      {half, -half, centre.y},
                      {half, half, centre.y},
                      {-half, half, centre.y}}});
                view.paint.add(mesh);
            };

            auto checkSeenBy = [&](const Vec3& centre, const Vec3& ahead)
            {
                auto image = view.imageFrom(centre + upwards * 10.f, centre, ahead);
                auto numAgreeing = 0;
                auto numCompared = 0;

                for (auto row = 0; row < numSteps; ++row)
                    for (auto column = 0; column < numSteps; ++column)
                    {
                        auto rightwards = ((float) column + 0.5f) / numSteps;
                        auto downwards = ((float) row + 0.5f) / numSteps;
                        auto isPaint = isPaintAround(rightwards, downwards);

                        if (!isPaint)
                            continue;

                        auto pixelAt = [&](float share)
                        {
                            return (int) ((float) middle
                                          + (share - 0.5f) * size * pixelsPerMetre);
                        };

                        auto brightness =
                            image.at(pixelAt(rightwards), pixelAt(downwards)).g;
                        ++numCompared;
                        numAgreeing += (brightness > 0.3f) == *isPaint;
                    }

                check(numCompared > 200);
                check(numAgreeing > numCompared * 97 / 100);
            };

            constexpr auto apart = 30.f;
            addSymbol(place, {0.f, -1.f});
            addSymbol(place + east * apart, {1.f, 0.f});

            checkSeenBy(place, north);
            checkSeenBy(place + east * apart, east);
        });

auto tPaintTone = test("RoadPaintMesh/toneDarkensTheColourAndKeepsTheSymbol") = []
{
    auto mesh = RoadPaintMesh {};
    auto stroke = RoadPaintStroke {
        .centre = place,
        .direction = {0.f, -1.f},
        .colour = eacp::GPU::UNorm8x4::fromFloats(1.f, 0.5f, 0.f, 1.f),
        .symbol = RoadPaintSymbol::BikeAndChevrons};

    mesh.add(stroke, upwards, {});
    stroke.colour.values[3] = 128;
    mesh.add(stroke, upwards, {});

    for (auto& piece: mesh.pieces)
        check(piece.symbol() == RoadPaintSymbol::BikeAndChevrons);

    auto& full = mesh.pieces[0].colourAndSymbol.values;
    auto& toned = mesh.pieces[1].colourAndSymbol.values;
    check(full[0] == 255 && full[1] == 128 && full[2] == 0);

    // Half the light is 188 of 255 in sRGB.
    check(toned[0] == 188 && toned[1] > 85 && toned[1] < 100 && toned[2] == 0);
};

auto tPaintSteady = test("RoadPaintRenderer/aLineThinnerThanAPixelIsSteady") =
    onRoad(
        [](PaintedView& view)
        {
            constexpr auto height = 20.f;
            constexpr auto pixelWidth = 0.36f;
            constexpr auto numSteps = 9;

            view.paint.add(meshOf({place, 80.f, pixelWidth / 3.f}));

            auto darkest = 1e9f;
            auto brightest = 0.f;

            for (auto step = 0; step < numSteps; ++step)
            {
                auto shift = west * (pixelWidth * (float) step / numSteps);
                auto image = view.imageFrom(
                    place + shift + upwards * height, place + shift, north);
                auto brightness = brightnessOfRow(image, middle);
                darkest = std::min(darkest, brightness);
                brightest = std::max(brightest, brightness);
            }

            // The tone curve brightens a line that two pixels share.
            check(darkest > 0.1f);
            check(darkest > 0.6f * brightest);
        });

auto tPaintFar = test("RoadPaintRenderer/farPaintFadesAndIsThenNotDrawn") = onRoad(
    [](PaintedView& view)
    {
        view.paint.add(meshOf({place, 300.f, 300.f}));

        auto brightnessFrom = [&](float height)
        {
            return view.imageFrom(place + upwards * height, place, north)
                .at(middle, middle)
                .g;
        };

        auto nearby = brightnessFrom(nearestFadingPaint * 0.9f);
        auto fading =
            brightnessFrom(std::lerp(nearestFadingPaint, farthestPaint, 0.6f));

        check(view.paint.lastDrawn().meshes == 1);
        check(fading < nearby - 0.1f && fading > 0.1f);

        check(brightnessFrom(farthestPaint + 1.f) < 0.05f);
        check(view.paint.lastDrawn().meshes == 0);
        check(view.paint.lastDrawn().triangles == 0);
    });

auto tPaintCorners = test("RoadPaintMesh/cornersAreKeptToAMillimetre") = []
{
    constexpr auto direction = eacp::Maths::Vec2 {0.6f, 0.8f};
    constexpr auto corners =
        std::array {RoadPaintCorner {-37.4871f, -1.4f, place.y - 18.123f},
                    RoadPaintCorner {12.3456f, -1.4f, place.y + 3.21f},
                    RoadPaintCorner {13.1f, 1.4f, place.y + 3.5f},
                    RoadPaintCorner {-37.4871f, 1.4f, place.y - 18.f}};

    auto mesh = RoadPaintMesh {};
    mesh.add(
        {.centre = place, .direction = direction, .length = 75.f, .width = 2.8f},
        upwards,
        corners);

    for (auto index = 0; index < (int) corners.size(); ++index)
    {
        auto& corner = corners[(std::size_t) index];
        auto expected = Vec3 {place.x + 0.6f * corner.along + 0.8f * corner.across,
                              corner.height,
                              place.z + 0.8f * corner.along - 0.6f * corner.across};
        auto decoded = mesh.pieces[0].cornerAt(index);

        check(length(decoded - expected) < 0.0015f);
        check(min(mesh.bounds.minimum, decoded) == mesh.bounds.minimum);
        check(max(mesh.bounds.maximum, decoded) == mesh.bounds.maximum);
    }
};

auto tPaintBytes = test("RoadPaintRenderer/gpuBytesCoverEveryPiece") = onRoad(
    [](PaintedView& view)
    {
        view.paint.add({});
        check(view.paint.meshCount() == 0 && view.paint.gpuBytes() == 0);

        view.paint.add(meshOf({place}));
        check(view.paint.meshCount() == 1);
        check(view.paint.gpuBytes() >= (std::int64_t) sizeof(RoadPaintPiece));
    });
} // namespace RoadPaintRendererTests
