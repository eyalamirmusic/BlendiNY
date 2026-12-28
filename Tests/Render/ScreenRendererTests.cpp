#include "Offscreen.h"

#include <blendiny/Render/FadingBakedLight.h>
#include <blendiny/Render/ScreenRenderer.h>
#include <blendiny/Render/ShadowCaster.h>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace nano;

namespace ScreenRendererTests
{
using namespace RenderTests;
using namespace blendiny::Render;

namespace
{
constexpr auto fieldOfView = std::numbers::pi_v<float> / 3.f;
constexpr auto nearDistance = 0.09f;

const auto red = Color::fromRGB(0xe02020);
const auto green = Color::fromRGB(0x20c040);
const auto blue = Color::fromRGB(0x2040e0);

constexpr auto everyPattern = std::array {ScreenPattern::Gradient,
                                          ScreenPattern::Blocks,
                                          ScreenPattern::Stripes,
                                          ScreenPattern::Ticker};

// Faces +z. `middle` is that of its picture.
ScreenMesh
    panelAt(const Vec3& middle, float width, float height, const ScreenLook& look)
{
    const auto left = middle - Vec3 {width, height, 0.f} * 0.5f;
    const auto foot = std::array {left, left + Vec3 {width, 0.f, 0.f}};
    auto mesh = ScreenMesh {};
    mesh.addPanel(look, {width, height}, foot);
    return mesh;
}

ScreenLook colourful(ScreenPattern pattern)
{
    return {.pattern = pattern, .colours = {red, green, blue}};
}

enum class Wall
{
    None,

    // White, behind the panel.
    White
};

// A place for a panel, looked at from the south.
struct SignView final : eacp::GPU::GPUView
{
    static constexpr auto distance = 10.f;
    static constexpr auto panelSize = 5.f;

    explicit SignView(int samples,
                      Wall wall = Wall::White,
                      const Vec3& place = {},
                      Lens lens = Lens::off)
        : meshes(samples)
        , screens(samples)
        , scene(samples, lens)
    {
        constexpr auto wallSize = 20.f;
        constexpr auto beforeTheWall = 0.3f;

        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});

        camera.eye = place + south * distance;
        camera.view = Mat4::lookAt(camera.eye, place, upwards);
        camera.verticalFov = fieldOfView;
        camera.nearPlane = nearDistance;

        if (wall == Wall::White)
        {
            auto mesh = Mesh {};
            addBoxFace(mesh,
                       place - south * (wallSize + beforeTheWall),
                       wallSize,
                       south,
                       {1.f, 0.f, 0.f},
                       Color::white());
            meshes.add(mesh);
        }

        light = withoutAir(mattDaylight());
        light.eye = camera.eye;
        meshes.setLight(light);
        screens.setLight(light);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        constexpr auto aspectRatio = 1.f;

        caster.draw(frame,
                    {.meshes = meshes.shadowCasters(), .walls = {}},
                    camera,
                    aspectRatio,
                    light.towardsSun);
        meshes.setShadow(caster);

        {
            auto pass = scene.beginPass(frame, {});
            const auto viewProjection =
                Mat4::perspectiveReversedZ(aspectRatio, fieldOfView, nearDistance)
                * camera.view;
            meshes.draw(pass, viewProjection);
            screens.draw(pass, viewProjection);
        }

        scene.present(frame, camera, light, shown);
    }

    Image picture()
    {
        auto image = renderToImage(1.f);
        check(image.isValid());
        return image;
    }

    ShadowCaster caster;
    MeshRenderer meshes;
    ScreenRenderer screens;
    SceneTarget scene;
    EACPModels::SceneCamera camera;
    blendiny::Render::Light light;
    ShownBakedLight shown;
};

// Half as wide as the panel in the image, and well inside it.
constexpr auto insidePanel = 9;
constexpr auto besidePanel = middle + 22;

float largestDifferenceInside(const Image& a, const Image& b)
{
    auto largest = 0.f;

    for (auto y = middle - insidePanel; y < middle + insidePanel; ++y)
        for (auto x = middle - insidePanel; x < middle + insidePanel; ++x)
        {
            const auto first = a.at(x, y);
            const auto second = b.at(x, y);
            largest = std::max({largest,
                                std::abs(first.r - second.r),
                                std::abs(first.g - second.g),
                                std::abs(first.b - second.b)});
        }

    return largest;
}

std::function<void()> withGpuSamples(void (*body)(int samples))
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        for (auto samples: {1, 4})
            body(samples);
    };
}
} // namespace

auto tSameInShade = test("ScreenRenderer/aPanelIsAsBrightInTheShade") =
    withGpuSamples(
        [](int samples)
        {
            constexpr auto towardsRoof = 60.f;
            constexpr auto halfRoof = 25.f;

            for (auto pattern: everyPattern)
            {
                const auto panel = panelAt({},
                                           SignView::panelSize,
                                           SignView::panelSize,
                                           colourful(pattern));

                auto sunny = SignView {samples};
                sunny.screens.add(panel);

                auto shaded = SignView {samples};
                shaded.screens.add(panel);
                shaded.meshes.add(boxAt(shaded.light.towardsSun * towardsRoof,
                                        halfRoof,
                                        Color::white()));

                const auto inSun = sunny.picture();
                const auto inShade = shaded.picture();

                check(inShade.at(besidePanel, middle).luminance()
                      < 0.8f * inSun.at(besidePanel, middle).luminance());
                check(largestDifferenceInside(inSun, inShade) == 0.f);
            }
        });

auto tSameInStreet = test("ScreenRenderer/theLensAddsNoShadeToAPanel") =
    withGpuSamples(
        [](int samples)
        {
            constexpr auto midtown = Vec3 {114.219f, 24.f, -6311.719f};
            const auto baked = BakedLight {BakedLightLevels::embedded()};

            auto view = SignView {samples, Wall::White, midtown, Lens::on};
            view.screens.add(panelAt(midtown,
                                     SignView::panelSize,
                                     SignView::panelSize,
                                     colourful(ScreenPattern::Gradient)));
            view.light.sunIntensity = 0.f;
            view.meshes.setLight(view.light);

            const auto open = view.picture();
            view.shown = {&baked, 1.f};
            const auto enclosed = view.picture();

            check(std::abs(enclosed.at(besidePanel, middle).luminance()
                           - open.at(besidePanel, middle).luminance())
                  > 0.02f);
            check(largestDifferenceInside(open, enclosed) == 0.f);
        });

auto tBright = test("ScreenRenderer/whiteIsBrighterThanAWallInTheSun") =
    withGpuSamples(
        [](int samples)
        {
            const auto white = Color::white();
            auto view = SignView {samples};
            view.screens.add(panelAt({},
                                     SignView::panelSize,
                                     SignView::panelSize,
                                     {.colours = {white, white, white}}));

            const auto image = view.picture();
            check(image.at(middle, middle).luminance()
                  > image.at(besidePanel, middle).luminance());
        });

auto tGradient = test("ScreenRenderer/aGradientRisesFromFirstToThird") =
    withGpuSamples(
        [](int samples)
        {
            auto view = SignView {samples};
            view.screens.add(panelAt({},
                                     SignView::panelSize,
                                     SignView::panelSize,
                                     colourful(ScreenPattern::Gradient)));

            const auto image = view.picture();
            const auto foot = image.at(middle, middle + insidePanel);
            const auto head = image.at(middle, middle - insidePanel);
            check(foot.r > foot.b);
            check(head.b > head.r);
        });

auto tColours = test("ScreenRenderer/patternsShowAllTheirColours") = withGpuSamples(
    [](int samples)
    {
        for (auto pattern: {ScreenPattern::Blocks, ScreenPattern::Stripes})
        {
            auto view = SignView {samples};
            view.screens.add(panelAt(
                {}, SignView::panelSize, SignView::panelSize, colourful(pattern)));

            const auto image = view.picture();
            auto numRed = 0;
            auto numGreen = 0;
            auto numBlue = 0;

            for (auto y = middle - insidePanel; y < middle + insidePanel; ++y)
                for (auto x = middle - insidePanel; x < middle + insidePanel; ++x)
                {
                    const auto pixel = image.at(x, y);
                    numRed += pixel.r > 1.5f * std::max(pixel.g, pixel.b);
                    numGreen += pixel.g > 1.5f * std::max(pixel.r, pixel.b);
                    numBlue += pixel.b > 1.5f * std::max(pixel.r, pixel.g);
                }

            check(numRed > 5);
            check(numGreen > 20);
            check(numBlue > 5);
        }
    });

auto tTime = test("ScreenRenderer/everyPatternChangesWithTimeAlone") =
    withGpuSamples(
        [](int samples)
        {
            for (auto pattern: everyPattern)
            {
                auto view = SignView {samples};
                view.screens.add(panelAt({},
                                         SignView::panelSize,
                                         SignView::panelSize,
                                         colourful(pattern)));

                const auto start = view.picture();
                view.screens.setTime(5.f);
                const auto later = view.picture();
                view.screens.setTime(0.f);

                check(largestDifferenceInside(start, later) > 0.02f);
                check(largestDifferenceInside(start, view.picture()) == 0.f);
            }
        });

auto tFar = test("ScreenRenderer/cellsSmallerThanAPixelGiveTheirAverage") =
    withGpuSamples(
        [](int samples)
        {
            constexpr auto farAway = 4000.f;

            for (auto pattern: {ScreenPattern::Blocks, ScreenPattern::Stripes})
            {
                auto view = SignView {samples, Wall::None};
                view.screens.add(panelAt({0.f, 0.f, -farAway},
                                         2.f * farAway,
                                         2.f * farAway,
                                         colourful(pattern)));

                const auto image = view.picture();
                const auto expected = image.at(middle, middle);
                check(expected.luminance() > 0.1f);

                for (auto y = middle - insidePanel; y < middle + insidePanel; ++y)
                    for (auto x = middle - insidePanel; x < middle + insidePanel;
                         ++x)
                        check(eacp::Testing::isNearColor(
                            image.at(x, y), expected, 0.05f));
            }
        });

auto tOneSided = test("ScreenRenderer/isHiddenByWhatStandsBeforeIt") =
    withGpuSamples(
        [](int samples)
        {
            auto view = SignView {samples};
            const auto without = view.picture();
            check(view.screens.lastDrawn().meshes == 0);

            view.screens.add(panelAt({0.f, 0.f, -1.f},
                                     SignView::panelSize,
                                     SignView::panelSize,
                                     colourful(ScreenPattern::Stripes)));
            const auto behindTheWall = view.picture();
            check(view.screens.lastDrawn().meshes == 1);
            check(view.screens.lastDrawn().triangles == 2);

            for (auto y = 0; y < imageSize; ++y)
                for (auto x = 0; x < imageSize; ++x)
                    check(eacp::Testing::isNearColor(
                        without.at(x, y), behindTheWall.at(x, y), 0.f));
        });
} // namespace ScreenRendererTests
