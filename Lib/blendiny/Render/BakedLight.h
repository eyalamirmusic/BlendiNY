#pragma once

#include <blendiny/World/BakedMap.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// A baked map with the smaller levels its texture gets: every one down to a single
// texel for heights, each the average of 2x2 texels, and none for bounced light.
struct BakedMapLevels
{
    explicit BakedMapLevels(World::BakedMap map);

    World::BakedGrid grid;
    eacp::GPU::MipChain chain;
};

struct BakedLightLevels
{
    // Slow, but safe to call from any thread.
    static BakedLightLevels embedded();

    BakedMapLevels roofHeights;
    BakedMapLevels bouncedLight;
};

// A point of the ground lies at (point - grid.origin) / grid.extent() in the
// texture. Reads outside it give its edge.
struct BakedMapTexture
{
    explicit BakedMapTexture(const BakedMapLevels& map);

    World::BakedGrid grid;

    // R8Unorm for heights, which are BakedMap::greatestHeight times the square of
    // the texel, and RGBA8Unorm for bounced light.
    eacp::GPU::Texture texture;

    // Linear, between levels too.
    eacp::GPU::Sampler sampler;
};

// Blendi's baked light on the GPU. Main thread only.
struct BakedLight
{
    explicit BakedLight(const BakedLightLevels& levels);

    // False when the device cannot hold textures of this size.
    bool isValid() const;

    BakedMapTexture roofHeights;
    BakedMapTexture bouncedLight;
};
} // namespace blendiny::Render
