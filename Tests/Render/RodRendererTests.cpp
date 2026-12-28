#include "RodScene.h"

using namespace nano;

namespace RodRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;

namespace
{
constexpr auto viewSize = 64;
constexpr auto viewMiddle = viewSize / 2;

// Of a view 1080 pixels high through a 65 degree lens.
constexpr auto focalLength = 848.f;

constexpr auto tenCentimetres = 0.1f;

// A surface looks the same from every side, and air changes nothing.
Light evenLight()
{
    auto light = withoutAir(mattDaylight());
    light.sunIntensity = 0.f;
    light.skyColour = {1.f, 1.f, 1.f};
    light.groundColour = light.skyColour;
    return light;
}

std::function<void()> withRodScene(void (*body)(RodScene& scene))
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
            auto scene = RodScene {samples, viewSize, viewSize};
            scene.setFocalLength(focalLength);
            scene.light = evenLight();
            body(scene);
        }
    };
}

// Straight ahead of an eye at the origin, a little out of level.
Rod rodAhead(float distance, float thickness = tenCentimetres)
{
    constexpr auto slope = 0.13f;
    constexpr auto halfLength = 150.f;

    return {.from = {-halfLength, -halfLength * slope, -distance},
            .to = {halfLength, halfLength * slope, -distance},
            .thickness = thickness};
}

float lengthOnScreenPerColumn(const Rod& rod)
{
    const auto along = rod.to - rod.from;
    return length(along) / std::abs(along.x);
}

// What a pixel holds that a white rod covers whole.
float wholePixel(int samples)
{
    auto scene = RodScene {samples, viewSize, viewSize};
    scene.setFocalLength(focalLength);
    scene.light = evenLight();
    scene.add({rodAhead(50.f, 10.f)});

    return scene.greensNow()[viewMiddle * viewSize + viewMiddle];
}

struct Columns
{
    float average() const
    {
        auto sum = 0.f;

        for (auto value: covered)
            sum += value;

        return sum / (float) covered.size();
    }

    float least() const { return *std::min_element(covered.begin(), covered.end()); }
    float most() const { return *std::max_element(covered.begin(), covered.end()); }

    // Pixels, from the left.
    Vector<float> covered;
};

Columns columnsOf(RodScene& scene)
{
    static const auto whole = std::array {wholePixel(1), wholePixel(4)};
    const auto greens = scene.greensNow();
    auto columns = Columns {};

    for (auto x = 0; x < viewSize; ++x)
    {
        auto sum = 0.f;

        for (auto y = 0; y < viewSize; ++y)
            sum += greens[y * viewSize + x];

        columns.covered.add(sum / whole[scene.scene.sampleCount() > 1 ? 1 : 0]);
    }

    return columns;
}

bool isWithin(float share, float actual, float expected)
{
    return std::abs(actual / expected - 1.f) < share;
}

bool isSamePicture(const Image& first, const Image& second)
{
    for (auto y = 0; y < viewSize; ++y)
        for (auto x = 0; x < viewSize; ++x)
            if (!eacp::Testing::isNearColor(first.at(x, y), second.at(x, y), 0.f))
                return false;

    return true;
}
} // namespace

auto tRodCoverage = test("RodRenderer/aRodCoversWhatItsTrueThicknessDoes") =
    withRodScene(
        [](RodScene& scene)
        {
            constexpr auto numSteps = 8;

            for (auto distance: {50.f, 500.f, 3000.f})
            {
                const auto rod = rodAhead(distance);
                const auto pixel = distance / focalLength;
                const auto expected =
                    rod.thickness / pixel * lengthOnScreenPerColumn(rod);

                auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
                view.setFocalLength(focalLength);
                view.light = evenLight();
                view.add({rod});

                for (auto step = 0; step < numSteps; ++step)
                {
                    const auto moved = pixel * (float) step / (float) numSteps;
                    const auto eye = Vec3 {0.f, moved, 0.f};
                    view.look(eye, eye + north);

                    const auto columns = columnsOf(view);
                    check(isWithin(0.05f, columns.average(), expected));
                    check(columns.least() > 0.5f * expected);
                    check(columns.most() < 2.f * expected);

                    if (view.scene.sampleCount() > 1)
                        check(columns.most() < 1.4f * columns.least());
                }
            }
        });

auto tRodParts = test("RodRenderer/theSolidAndTheThinPartMeetWithoutAGap") =
    withRodScene(
        [](RodScene& scene)
        {
            const auto rod = Rod {.from = {-1.5f, -0.6f, -20.f},
                                  .to = {80.f, -20.f, -2400.f},
                                  .thickness = tenCentimetres};
            scene.add({rod});
            const auto columns = columnsOf(scene);
            check(scene.rods.lastDrawnSolid().rods == 1);
            check(scene.rods.lastDrawnThin().rods == 1);

            const auto along = rod.to - rod.from;
            constexpr auto columnsAveraged = 4;

            for (auto first = 0; first + columnsAveraged <= viewMiddle + 24;
                 first += columnsAveraged)
            {
                auto actual = 0.f;
                auto expected = 0.f;

                for (auto x = first; x < first + columnsAveraged; ++x)
                {
                    const auto slope =
                        ((float) (x - viewMiddle) + 0.5f) / focalLength;
                    const auto place = (-slope * rod.from.z - rod.from.x)
                                       / (along.x + slope * along.z);
                    const auto depth = -(rod.from.z + along.z * place);

                    // Of the line on the screen, per pixel to the right.
                    const auto fall =
                        (along.y * depth + along.z * (rod.from.y + along.y * place))
                        / (along.x * depth
                           + along.z * (rod.from.x + along.x * place));
                    const auto perColumn = std::sqrt(1.f + fall * fall);

                    if (place < 0.f || place > 1.f)
                        continue;

                    check(columns.covered[x] > 0.f);
                    actual += columns.covered[x];
                    expected += rod.thickness * focalLength / depth * perColumn;
                }

                if (expected > 0.f)
                    check(std::abs(actual / expected - 1.f) < 0.3f);
            }
        });

auto tRodSun = test("RodRenderer/theSunLightsAThinRodEvenlyAlongIt") = withRodScene(
    [](RodScene& scene)
    {
        auto round = rodAhead(150.f);
        auto square = round;
        square.shape = RodShape::Square;
        square.from.y += 4.f;
        square.to.y += 4.f;

        for (const auto& rod: {round, square})
        {
            auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
            view.setFocalLength(focalLength);
            view.light = withoutAir(lightAt({}, 0.f));
            view.look({0.f, rod.to.y - round.to.y, 0.f},
                      {0.f, rod.to.y - round.to.y, -1.f});
            view.add({rod});

            const auto greens = view.greensNow();
            auto brightest = 0.f;
            auto darkest = 1.f;

            for (auto green: greens)
                if (green > 0.f)
                {
                    brightest = std::max(brightest, green);
                    darkest = std::min(darkest, green);
                }

            check(brightest > 0.f);

            if (view.scene.sampleCount() == 1)
                check(darkest > 0.95f * brightest);
        }
    });

auto tRodEmpty = test("RodRenderer/anEmptyRendererChangesNoPicture") = withRodScene(
    [](RodScene& scene)
    {
        scene.light = lightAt({}, 0.f);
        scene.camera.verticalFov = 1.f;
        scene.hasShadows = true;
        scene.hasSky = true;
        scene.addGround();
        scene.ground.add(boxAt({0.f, 1.f, -10.f}, 1.f, Color::white()));
        scene.look({0.f, 2.f, 0.f}, {0.f, 1.5f, -10.f});

        scene.hasRods = false;
        const auto without = scene.imageNow();
        scene.hasRods = true;
        scene.add({});
        scene.add({Rod {}});

        check(isSamePicture(scene.imageNow(), without));
        check(scene.rods.rodCount() == 0);
        check(scene.rods.lastDrawnSolid().drawCalls == 0);
        check(scene.rods.lastDrawnThin().drawCalls == 0);
    });

auto tRodSky = test("RodRenderer/theSkyIsBehindBothParts") = withRodScene(
    [](RodScene& scene)
    {
        scene.hasSky = true;
        scene.look({}, north + upwards * 0.3f);
        const auto sky = scene.imageNow();

        for (auto distance: {5.f, 200.f})
        {
            auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
            view.setFocalLength(focalLength);
            view.light = scene.light;
            view.hasSky = true;
            view.look({}, north + upwards * 0.3f);

            auto rod = rodAhead(distance);
            rod.from.y += 0.3f * distance;
            rod.to.y += 0.3f * distance;
            rod.colour = Color::black();
            view.add({rod});

            const auto image = view.imageNow();
            auto darkened = 0;

            for (auto x = 0; x < viewSize; ++x)
            {
                auto isDarkened = false;

                for (auto y = 0; y < viewSize; ++y)
                    isDarkened |= image.at(x, y).luminance()
                                  < sky.at(x, y).luminance() - 0.02f;

                darkened += isDarkened;
            }

            check(darkened == viewSize);
        }
    });

auto tRodFar = test("RodRenderer/rodsTakeTheirFarThickness") = withRodScene(
    [](RodScene& scene)
    {
        auto coveredAt = [&](float distance, std::optional<float> farThickness)
        {
            auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
            view.setFocalLength(focalLength);
            view.light = evenLight();
            auto rod = rodAhead(distance);
            rod.farThickness = farThickness;
            view.add({rod});
            const auto covered = columnsOf(view).average();
            const auto isSent = view.rods.lastDrawnSolid().rods > 0
                                || view.rods.lastDrawnThin().rods > 0;
            check(isSent == (farThickness != 0.f || distance < rodThicknessEaseEnd));

            return covered * distance / (focalLength * lengthOnScreenPerColumn(rod));
        };

        check(isWithin(0.05f, coveredAt(100.f, 0.5f), tenCentimetres));
        check(isWithin(0.05f, coveredAt(700.f, 0.5f), 0.5f));
        check(isWithin(0.05f, coveredAt(100.f, 0.f), tenCentimetres));
        check(coveredAt(500.f, 0.f) < 0.5f * tenCentimetres);
        check(coveredAt(700.f, 0.f) == 0.f);
    });

auto tRodSquare = test("RodRenderer/aSquareRodTurnsASideWhereItIsTold") =
    withRodScene(
        [](RodScene& scene)
        {
            auto coveredFacing = [&](const Vec3& facing)
            {
                auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
                view.setFocalLength(focalLength);
                view.light = evenLight();
                auto rod = rodAhead(100.f, 0.8f);
                rod.shape = RodShape::Square;
                rod.facing = facing;
                view.add({rod});

                return columnsOf(view).average() * 100.f
                       / (focalLength * lengthOnScreenPerColumn(rod));
            };

            check(isWithin(0.04f, coveredFacing(upwards), 0.8f));
            check(isWithin(0.04f, coveredFacing(south), 0.8f));
            check(isWithin(0.04f,
                           coveredFacing(upwards + south),
                           0.8f * std::numbers::sqrt2_v<float>));
            check(isWithin(0.04f, coveredFacing({1.f, 0.13f, 0.f}), 0.8f));
        });

auto tRodShadow = test("RodRenderer/onlyThickRodsCastShadows") = withRodScene(
    [](RodScene& scene)
    {
        constexpr auto height = 5.f;

        for (auto thickness: {0.2f, 0.4f})
        {
            auto view = RodScene {scene.scene.sampleCount(), viewSize, viewSize};
            view.light = lightAt({}, 0.f);
            view.hasShadows = true;
            view.addGround();

            const auto towardsSun = view.light.towardsSun;
            const auto place =
                Vec3 {-towardsSun.x, 0.f, -towardsSun.z} * (height / towardsSun.y);
            view.look(place + upwards * 3.f, place, north);

            const auto open = view.imageNow().at(viewMiddle, viewMiddle);
            view.add({{.from = {-10.f, height, 0.f},
                       .to = {10.f, height, 0.f},
                       .thickness = thickness}});
            const auto shaded = view.imageNow().at(viewMiddle, viewMiddle);

            const auto isShaded = shaded.luminance() < 0.8f * open.luminance();
            check(isShaded == (thickness >= thinnestCastingRod));
        }
    });

auto tRodCulling = test("RodRenderer/groupsOutOfViewAreNotDrawn") = withRodScene(
    [](RodScene& scene)
    {
        const auto shape = scene.rods.gpuBytes();
        auto behind = rodAhead(-100.f);
        scene.add({rodAhead(2.f), rodAhead(3.f)});
        scene.add({rodAhead(1000.f)});
        scene.add({behind});
        scene.imageNow();

        check(scene.rods.lastDrawnSolid().rods == 2);
        check(scene.rods.lastDrawnSolid().drawCalls == 1);
        check(scene.rods.lastDrawnSolid().triangles == 16);
        check(scene.rods.lastDrawnThin().rods == 1);
        check(scene.rods.rodCount() == 4);
        check(scene.rods.gpuBytes() == shape + 4 * 36);
    });
} // namespace RodRendererTests
