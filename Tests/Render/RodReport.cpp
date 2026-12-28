#include "RodScene.h"

#include <eacp/Core/Utils/Time.h>

#include <algorithm>
#include <cstdio>
#include <limits>
#include <string>

namespace RodReport
{
using namespace RenderTests;
using namespace blendiny::Render;
using eacp::Vector;
using eacp::Time::Samples;

constexpr auto width = 1920;
constexpr auto height = 1080;
constexpr auto samplesPerPixel = 4;
constexpr auto fieldOfView = 65.f * std::numbers::pi_v<float> / 180.f;

constexpr auto numSpans = 7;
constexpr auto spanLength = 400.f;
constexpr auto hangersPerSpan = 100;
constexpr auto numBays = 60;
constexpr auto deckHeight = 45.f;
constexpr auto halfRoad = 12.f;

// Made-up spans one behind the other, each a group: cables of short pieces,
// hangers, and trusses along the road. They run north from `start`.
Vector<Rod> spanAt(const Vec3& start)
{
    constexpr auto sag = 70.f;
    constexpr auto trussHeight = 6.f;
    const auto steel = Color::fromRGB(0x8b9497);
    const auto grey = Color::fromRGB(0xa9aca8);
    auto rods = Vector<Rod> {};

    auto cableHeight = [&](float share)
    {
        const auto fromMiddle = 2.f * share - 1.f;
        return deckHeight + 8.f + sag * fromMiddle * fromMiddle;
    };

    for (auto side: {-halfRoad, halfRoad})
    {
        auto at = [&](float share, float y)
        { return start + Vec3 {side, y, -share * spanLength}; };

        for (auto index = 0; index < hangersPerSpan; ++index)
        {
            const auto share = (float) index / (float) hangersPerSpan;
            const auto next = (float) (index + 1) / (float) hangersPerSpan;
            const auto top = cableHeight(share);

            rods.add({.from = at(share, top),
                      .to = at(next, cableHeight(next)),
                      .thickness = 0.5f,
                      .colour = grey});
            rods.add({.from = at(share, top),
                      .to = at(share, deckHeight),
                      .thickness = 0.06f,
                      .colour = grey});
        }

        for (auto index = 0; index < numBays; ++index)
        {
            const auto share = (float) index / (float) numBays;
            const auto next = (float) (index + 1) / (float) numBays;
            const auto isRising = index % 2 == 0;
            const auto low = deckHeight;
            const auto high = deckHeight + trussHeight;

            auto addBar = [&](const Vec3& from, const Vec3& to, float thickness)
            {
                rods.add({.from = from,
                          .to = to,
                          .thickness = thickness,
                          .colour = steel,
                          .shape = RodShape::Square,
                          .facing = {1.f, 0.f, 0.f}});
            };

            addBar(at(share, low), at(next, low), 0.35f);
            addBar(at(share, high), at(next, high), 0.35f);
            addBar(at(share, isRising ? low : high),
                   at(next, isRising ? high : low),
                   0.2f);
        }
    }

    return rods;
}

void addSpans(RodScene& scene)
{
    for (auto span = 0; span < numSpans; ++span)
        scene.add(spanAt({0.f, 0.f, -(float) span * spanLength}));
}

void save(RodScene& scene, const std::string& path)
{
    scene.imageNow().save(eacp::FilePath {path});
    std::printf("%s: %d rods solid, %d thin\n",
                path.c_str(),
                scene.rods.lastDrawnSolid().rods,
                scene.rods.lastDrawnThin().rods);
}

struct View
{
    std::string name;
    Vec3 eye;
    Vec3 target;
};

Vector<View> views()
{
    return {{"road", {0.f, 48.f, 30.f}, {0.f, 60.f, -200.f}},
            {"beside", {60.f, 50.f, 20.f}, {0.f, 60.f, -160.f}},
            {"far", {900.f, 90.f, 600.f}, {0.f, 60.f, -1000.f}},
            {"farther", {3000.f, 120.f, -1400.f}, {0.f, 60.f, -1400.f}}};
}

void measure(RodScene& scene)
{
    constexpr auto numRounds = 12;
    constexpr auto settlingFrames = 8;
    constexpr auto framesPerRound = 25;

    auto without = Samples {};
    auto with = Samples {};

    for (auto round = 0; round < numRounds; ++round)
        for (auto hasRods: {false, true})
            for (auto frame = 0; frame < settlingFrames + framesPerRound; ++frame)
            {
                scene.hasRods = hasRods;
                scene.imageNow();

                if (frame >= settlingFrames)
                    (hasRods ? with : without)
                        .add(eacp::GPU::Device::shared()
                                 .lastFrameTimings()
                                 .milliseconds);
            }

    std::printf("  GPU without: %s\n", without.describe().c_str());
    std::printf("  GPU with:    %s\n", with.describe().c_str());
    std::printf("  difference of the medians: %.3f ms\n",
                with.median() - without.median());
}

void measureShadows(RodScene& scene, RodScene& withoutRods)
{
    constexpr auto numFrames = 200;

    for (auto* each: {&withoutRods, &scene})
    {
        auto times = Samples {};
        each->hasShadows = true;
        each->hasRods = false;

        for (auto frame = 0; frame < numFrames; ++frame)
        {
            each->imageNow();
            times.add(eacp::GPU::Device::shared().lastFrameTimings().milliseconds);
        }

        std::printf("  GPU, shadow maps %s rods: %s\n",
                    each == &scene ? "with" : "without",
                    times.describe().c_str());
    }
}

void prepare(RodScene& scene)
{
    scene.camera.verticalFov = fieldOfView;
    scene.addGround();
    scene.hasSky = true;
    scene.hasShadows = true;
}

// Rods of the same thicknesses at three distances, the thickest on top. Round ones
// are on the left.
void saveDistances(const std::string& folder)
{
    for (auto distance: {40.f, 400.f, 3000.f})
    {
        auto rods = Vector<Rod> {};
        const auto reach = distance * 0.3f;
        auto thickness = 0.4f;

        for (auto row = 0; row < 5; ++row)
        {
            const auto y = distance * (0.16f - 0.06f * (float) row);

            for (auto shape: {RodShape::Round, RodShape::Square})
            {
                const auto side = shape == RodShape::Round ? -1.f : 1.f;
                rods.add({.from = {side * 0.02f * distance, y, -distance},
                          .to = {side * reach, y + 0.02f * distance, -distance},
                          .thickness = thickness,
                          .colour = Color::fromRGB(0x40464a),
                          .shape = shape});
            }

            thickness *= 0.5f;
        }

        auto view = RodScene {samplesPerPixel, 480, 270};
        view.setFocalLength(848.f * 0.45f);
        view.hasSky = true;
        view.look({0.f, 0.f, 0.f}, {0.f, 0.05f, -1.f});
        view.add(rods);
        save(view,
             folder + "/rods-40cm-to-2cm-at-" + std::to_string((int) distance)
                 + "m.png");
    }
}

struct CoveredColumns
{
    float average = 0.f;
    float least = std::numeric_limits<float>::max();
    float most = 0.f;
};

CoveredColumns columnsUnder(int samples, float distance, float thickness)
{
    constexpr auto side = 64;
    constexpr auto slope = 0.13f;
    constexpr auto halfLength = 150.f;

    auto view = RodScene {samples, side, side};
    view.setFocalLength(848.f);
    view.light = withoutAir(lightAt({}, 0.f));
    view.light.sunIntensity = 0.f;
    view.light.groundColour = view.light.skyColour;
    view.add({{.from = {-halfLength, -halfLength * slope, -distance},
               .to = {halfLength, halfLength * slope, -distance},
               .thickness = thickness}});

    const auto greens = view.greensNow();
    auto columns = CoveredColumns {};

    for (auto x = 0; x < side; ++x)
    {
        auto sum = 0.f;

        for (auto y = 0; y < side; ++y)
            sum += greens[y * side + x];

        columns.average += sum / (float) side;
        columns.least = std::min(columns.least, sum);
        columns.most = std::max(columns.most, sum);
    }

    return columns;
}

// Of a rod of 10 cm, in pixels down each column of the picture.
void printCoverage()
{
    constexpr auto slopeOnScreen = 1.0084f;

    for (auto samples: {1, 4})
    {
        const auto whole = columnsUnder(samples, 50.f, 20.f).most / 64.f;

        for (auto distance: {50.f, 500.f, 3000.f})
        {
            const auto columns = columnsUnder(samples, distance, 0.1f);
            std::printf("%d samples, %4.0f m: true %.4f, drawn %.4f, columns "
                        "from %.4f to %.4f\n",
                        samples,
                        distance,
                        84.8f / distance * slopeOnScreen,
                        columns.average / whole,
                        columns.least / whole,
                        columns.most / whole);
        }
    }
}

void report(const std::string& folder)
{
    printCoverage();
    saveDistances(folder);

    auto scene = RodScene {samplesPerPixel, width, height};
    auto withoutRods = RodScene {samplesPerPixel, width, height};
    prepare(scene);
    prepare(withoutRods);
    addSpans(scene);
    std::printf("%d rods, %lld bytes\n",
                scene.rods.rodCount(),
                (long long) scene.rods.gpuBytes());

    for (const auto& view: views())
    {
        scene.hasRods = true;
        scene.hasShadows = true;
        scene.look(view.eye, view.target);
        withoutRods.look(view.eye, view.target);
        save(scene, folder + "/spans-" + view.name + ".png");
        measure(scene);
        measureShadows(scene, withoutRods);
    }
}
} // namespace RodReport

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::puts("Usage: RodReport <folder for the pictures>");
        return 1;
    }

    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("No GPU");
        return 1;
    }

    RodReport::report(argv[1]);
    return 0;
}
