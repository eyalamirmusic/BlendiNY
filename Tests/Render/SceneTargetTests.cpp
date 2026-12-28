#include "Offscreen.h"

using namespace nano;

namespace SceneTargetTests
{
using namespace RenderTests;

auto tGreys = test("SceneTarget/linearGreysAreToneMapped") = onGpu(
    [](OffscreenView& view)
    {
        struct Grey
        {
            float radiance;
            int shown;
        };

        for (const auto& grey: {Grey {0.f, 0x000000},
                                Grey {0.18f, 0x868686},
                                Grey {0.5f, 0xcacaca},
                                Grey {1.f, 0xe5e5e5},
                                Grey {2.f, 0xf3f3f3}})
        {
            view.background = {grey.radiance, grey.radiance, grey.radiance};
            const auto image = view.imageNow();

            check(shows(image.at(middle, middle), grey.shown));
            check(shows(image.at(0, 0), grey.shown));
            check(shows(image.at(imageSize - 1, imageSize - 1), grey.shown));
        }
    });

auto tResized = test("SceneTarget/followsTheFrameSize") = onGpu(
    [](OffscreenView& view)
    {
        constexpr auto larger = 2 * imageSize;

        view.background = {0.5f, 0.5f, 0.5f};
        view.imageNow();
        view.setBounds({0.f, 0.f, (float) larger, (float) imageSize});

        const auto image = view.imageNow();
        check(image.width() == larger);
        check(shows(image.at(larger - 1, imageSize - 1), 0xcacaca));
    });

auto tSmoothEdges = test("SceneTarget/onlySeveralSamplesSmoothAnEdge") = onGpu(
    [](OffscreenView& view)
    {
        view.renderer.add(boxAt({0.f, 0.f, -10.f}, 2.f, Color::white()));

        constexpr auto tilted = Vec3 {0.3f, 1.f, 0.f};
        const auto image = view.imageLooking(north, {}, normalize(tilted));
        const auto inside = image.at(middle, middle).luminance();
        auto blended = 0;

        for (auto y = 0; y < imageSize; ++y)
            for (auto x = 0; x < imageSize; ++x)
            {
                const auto shade = image.at(x, y).luminance();
                blended += shade > 0.02f && shade < inside - 0.02f;
            }

        check((blended > 0) == (view.scene.sampleCount() > 1));
    });
} // namespace SceneTargetTests
