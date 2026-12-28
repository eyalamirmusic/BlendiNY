#pragma once

#include "Common.h"

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

#include <eacp/GPU/GPU.h>

#include <cstdio>
#include <functional>

namespace RenderTests
{
struct FloatTexel
{
    Vec3 colour;
    float alpha = 0.f;
};

// Runs a shader over a target of floats, whose texels it then reads.
template <typename Shader>
struct FloatView final : eacp::GPU::GPUView
{
    explicit FloatView(int widthToUse)
        : width(widthToUse)
        , written(eacp::GPU::Device::shared().makeTexture(
              {.width = widthToUse,
               .height = 1,
               .format = eacp::GPU::TextureFormat::RGBA32Float,
               .renderTarget = true},
              nullptr))
    {
        setSampleCount(1);
        setBounds({0.f, 0.f, 8.f, 8.f});

        auto pipeline = eacp::GPU::RenderPipelineDescriptor {};
        pipeline.colorFormat =
            eacp::GPU::pixelFormatFor(eacp::GPU::TextureFormat::RGBA32Float);
        shader.setVertices(EACPModels::Blocks::fullscreenCorners);
        shader.prepare(pipeline);
    }

    void render(eacp::GPU::Frame& frame) override
    {
        {
            auto pass = frame.beginPass(written);
            pass.draw(shader);
        }

        auto pass = frame.beginPass();
    }

    eacp::Vector<FloatTexel> texels()
    {
        nano::check(renderToImage(1.f).isValid());

        auto read = eacp::Vector<FloatTexel> {};
        read.resize(width);
        written.read(read.data());
        return read;
    }

    int width;
    Shader shader;
    eacp::GPU::Texture written;
};

// CTest reports a case that prints the message as skipped, not passed.
inline std::function<void()> whereThereIsAGpu(void (*body)())
{
    return [body]
    {
        if (!eacp::GPU::Device::shared().isValid())
        {
            std::puts("SKIPPED: no GPU");
            return;
        }

        body();
    };
}
} // namespace RenderTests
