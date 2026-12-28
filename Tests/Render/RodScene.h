#pragma once

#include "Offscreen.h"

#include <blendiny/Render/RodRenderer.h>
#include <blendiny/Render/SkyDome.h>

#include <eacp/GPU/Codegen/PackedScalars.h>

#include <cmath>

namespace RenderTests
{
using blendiny::Render::Rod;

// Rods and a flat grey ground, with or without the sky, as large as asked for.
struct RodScene final : eacp::GPU::GPUView
{
    RodScene(int samples, int width, int height)
        : ground(samples)
        , rods(samples)
        , sky(samples)
        , scene(samples)
        , readable(
              eacp::GPU::Device::shared().makeTexture({.width = width,
                                                       .height = height,
                                                       .format = SceneTarget::format,
                                                       .renderTarget = true,
                                                       .depth = true,
                                                       .clearDepth = 0.f,
                                                       .sampleCount = samples},
                                                      nullptr))
        , size {(float) width, (float) height}
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, size.x, size.y});
        caster.addSource(rods);
        look({}, north);
    }

    void addGround(float height = 0.f)
    {
        constexpr auto halfWidth = 2000.f;
        ground.add(boxAt(
            {0.f, height - halfWidth, 0.f}, halfWidth, Color::fromRGB(0x8a8a86)));
    }

    void add(const eacp::Vector<Rod>& group)
    {
        rods.add({group.data(), (std::size_t) group.size()});
    }

    void look(const Vec3& eye, const Vec3& target, const Vec3& up = upwards)
    {
        camera.eye = eye;
        camera.view = Mat4::lookAt(eye, target, up);
    }

    // Pixels per radian in the middle of the picture.
    float focalLength() const
    {
        return 0.5f * size.y / std::tan(0.5f * camera.verticalFov);
    }

    void setFocalLength(float pixels)
    {
        camera.verticalFov = 2.f * std::atan(0.5f * size.y / pixels);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        light.eye = camera.eye;
        ground.setLight(light);
        rods.setLight(light);
        sky.setLight(light);

        if (hasShadows)
        {
            caster.draw(frame,
                        {.meshes = ground.shadowCasters(), .walls = {}},
                        camera,
                        size.x / size.y,
                        light.towardsSun);
            ground.setShadow(caster);
            rods.setShadow(caster);
        }

        if (isReading)
        {
            auto pass = frame.beginPass(
                readable, {.clearColor = Color::black(), .clearDepth = 0.f});
            drawScene(pass);
        }

        {
            auto pass = scene.beginPass(frame, {});
            drawScene(pass);
        }

        scene.present(frame);
    }

    void drawScene(eacp::GPU::RenderPass& pass)
    {
        constexpr auto nearDistance = 0.09f;
        const auto viewProjection = Mat4::perspectiveReversedZ(size.x / size.y,
                                                               camera.verticalFov,
                                                               nearDistance)
                                    * camera.view;
        ground.draw(pass, viewProjection);

        if (hasRods)
            rods.drawSolid(pass, viewProjection, camera.eye, size);

        if (hasSky)
            sky.draw(pass, viewProjection);

        if (hasRods)
            rods.drawThin(pass, viewProjection, camera.eye, size);
    }

    Image imageNow()
    {
        auto image = renderToImage(1.f);
        nano::check(image.isValid());
        return image;
    }

    // The green of each pixel as the scene holds it, row by row, before the tone
    // curve.
    eacp::Vector<float> greensNow()
    {
        constexpr auto channels = 4;
        isReading = true;
        imageNow();
        isReading = false;

        const auto pixels = (int) size.x * (int) size.y;
        auto halves = eacp::Vector<std::uint16_t> {};
        halves.resize(pixels * channels);
        readable.read(halves.data());

        auto greens = eacp::Vector<float> {};

        for (auto pixel = 0; pixel < pixels; ++pixel)
            greens.add(eacp::GPU::halfToFloat(halves[pixel * channels + 1]));

        return greens;
    }

    blendiny::Render::ShadowCaster caster;
    MeshRenderer ground;
    blendiny::Render::RodRenderer rods;
    blendiny::Render::SkyDome sky;
    SceneTarget scene;
    eacp::GPU::Texture readable;
    EACPModels::SceneCamera camera;
    blendiny::Render::Light light = blendiny::Render::lightAt({}, 0.f);
    blendiny::Render::Vec2 size;
    bool hasShadows = false;
    bool hasRods = true;
    bool hasSky = false;

private:
    bool isReading = false;
};
} // namespace RenderTests
