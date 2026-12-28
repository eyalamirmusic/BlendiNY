#pragma once

#include "Common.h"

#include <blendiny/Render/MeshRenderer.h>
#include <blendiny/Render/SceneTarget.h>

#include <eacp/TestSupport/Pixels.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <numbers>

namespace RenderTests
{
using blendiny::Render::Mat4;
using blendiny::Render::MeshRenderer;
using blendiny::Render::SceneTarget;
using eacp::Graphics::Image;

constexpr auto imageSize = 64;
constexpr auto middle = imageSize / 2;

constexpr auto north = Vec3 {0.f, 0.f, -1.f};
constexpr auto south = Vec3 {0.f, 0.f, 1.f};
constexpr auto west = Vec3 {-1.f, 0.f, 0.f};
constexpr auto upwards = Vec3 {0.f, 1.f, 0.f};
constexpr auto downwards = Vec3 {0.f, -1.f, 0.f};

// The afternoon without highlights, in which a face looks the same from every side.
inline blendiny::Render::Light mattDaylight()
{
    auto light = blendiny::Render::lightAt({}, 0.f);
    light.highlightStrength = 0.f;
    return light;
}

// Neither fogged nor faded into the sky.
inline blendiny::Render::Light withoutAir(blendiny::Render::Light light)
{
    constexpr auto outOfSight = 1'000'000.f;

    light.fogDensity = 0.f;
    light.horizonFadeStart = outOfSight;
    light.horizonFadeEnd = 2.f * outOfSight;
    return light;
}

// In mattDaylight() until its renderer is given another light.
struct OffscreenView final : eacp::GPU::GPUView
{
    explicit OffscreenView(int samples)
        : renderer(samples)
        , scene(samples)
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, (float) imageSize, (float) imageSize});
        renderer.setLight(mattDaylight());
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = scene.beginPass(frame, background);
            renderer.draw(pass, viewProjection);
        }

        scene.present(frame);
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    Image imageLooking(const Vec3& direction,
                       const Vec3& eye = {},
                       const Vec3& up = upwards)
    {
        constexpr auto fieldOfView = std::numbers::pi_v<float> / 3.f;
        constexpr auto nearDistance = 0.09f;

        viewProjection = Mat4::perspectiveReversedZ(1.f, fieldOfView, nearDistance)
                         * Mat4::lookAt(eye, eye + direction, up);

        return imageNow();
    }

    MeshRenderer renderer;
    SceneTarget scene;
    Vec3 background;
    Mat4 viewProjection;
};

// Runs `body` with one sample a pixel, then with four. CTest reports a case
// that prints the message as skipped, not passed.
inline std::function<void()> onGpu(void (*body)(OffscreenView&))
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
            auto view = OffscreenView {samples};
            body(view);
        }
    };
}

inline bool isUntouched(const Color& pixel)
{
    return eacp::Testing::isNearColor(pixel, Color::black(), 0.001f);
}

// The tone curve mixes a little of each channel into the others.
inline bool isRed(const Color& pixel)
{
    return pixel.r > 0.5f && pixel.r > 1.4f * std::max(pixel.g, pixel.b);
}

inline bool isGreen(const Color& pixel)
{
    return pixel.g > 0.5f && pixel.g > 1.4f * std::max(pixel.r, pixel.b);
}

// Within one 8-bit step of 0xrrggbb.
inline bool shows(const Color& pixel, int rgb)
{
    return eacp::Testing::isNearRgb8(
        pixel, rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff, 1);
}

// A triangle that lies flat, from one kilometre north of the origin to four.
inline blendiny::Render::Mesh flatLandToTheNorth(const Color& nearColour,
                                                 const Color& farColour)
{
    auto land = blendiny::Render::Mesh {};
    const auto left = land.addVertex({-900.f, 0.f, -1000.f}, upwards, nearColour);
    const auto right = land.addVertex({900.f, 0.f, -1000.f}, upwards, nearColour);
    const auto tip = land.addVertex({0.f, 0.f, -4000.f}, upwards, farColour);

    land.addTriangle(left, right, tip);
    return land;
}

inline float brightestOf(const Image& image)
{
    auto brightest = 0.f;

    for (auto y = 0; y < imageSize; ++y)
        for (auto x = 0; x < imageSize; ++x)
        {
            const auto pixel = image.at(x, y);
            brightest = std::max({brightest, pixel.r, pixel.g, pixel.b});
        }

    return brightest;
}

// Each view shows flatLandToTheNorth(): `palest` in the paler colour alone, and the
// others from one colour to the other. Looks at them almost edge on.
template <typename View>
void checkNoneOutshines(View& palest, std::initializer_list<View*> blended)
{
    constexpr auto oneStep = 1.f / 255.f;
    constexpr auto numHeights = 40;
    auto numSeen = 0;

    for (auto index = 1; index <= numHeights; ++index)
    {
        const auto eye = Vec3 {0.f, (float) index, 0.f};
        const auto limit = brightestOf(palest.imageLooking(north, eye));
        numSeen += limit > 0.f ? 1 : 0;

        for (auto* each: blended)
            nano::check(brightestOf(each->imageLooking(north, eye))
                        <= limit + oneStep);
    }

    nano::check(numSeen > 0);
}
} // namespace RenderTests
