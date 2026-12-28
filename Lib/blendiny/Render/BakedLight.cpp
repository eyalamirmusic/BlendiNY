#include "BakedLight.h"

#include <utility>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
TextureFormat formatOf(const World::BakedGrid& grid)
{
    return grid.bytesPerTexel() == 1 ? TextureFormat::R8Unorm
                                     : TextureFormat::RGBA8Unorm;
}

MipChain levelsOf(World::BakedMap map)
{
    auto& grid = map.grid;

    if (grid.kind != World::BakedMapKind::BouncedLight)
        return buildMipChain(
            map.texels.data(), grid.columns, grid.rows, formatOf(grid));

    auto chain = MipChain {};
    chain.levels.add(std::move(map.texels));
    return chain;
}

Texture textureOf(const BakedMapLevels& map)
{
    const auto descriptor = TextureDescriptor {.width = map.grid.columns,
                                               .height = map.grid.rows,
                                               .format = formatOf(map.grid),
                                               .mipLevels = map.chain.levelCount()};

    auto levels = eacp::Vector<TextureSubresource> {};

    for (auto level = 0; level < map.chain.levelCount(); ++level)
        levels.add({.level = level, .pixels = map.chain.level(level)});

    return Device::shared().makeTextureFromSubresources(descriptor, levels);
}

Sampler linearSampler()
{
    auto descriptor = SamplerDescriptor {};
    descriptor.minFilter = SamplerFilter::Linear;
    descriptor.magFilter = SamplerFilter::Linear;
    descriptor.mipFilter = SamplerMipFilter::Linear;

    return Device::shared().makeSampler(descriptor);
}
} // namespace

BakedMapLevels::BakedMapLevels(World::BakedMap map)
    : grid(map.grid)
    , chain(levelsOf(std::move(map)))
{
}

BakedLightLevels BakedLightLevels::embedded()
{
    return {BakedMapLevels {World::BakedMap::embeddedRoofHeights()},
            BakedMapLevels {World::BakedMap::embeddedBouncedLight()}};
}

BakedMapTexture::BakedMapTexture(const BakedMapLevels& map)
    : grid(map.grid)
    , texture(textureOf(map))
    , sampler(linearSampler())
{
}

BakedLight::BakedLight(const BakedLightLevels& levels)
    : roofHeights(levels.roofHeights)
    , bouncedLight(levels.bouncedLight)
{
}

bool BakedLight::isValid() const
{
    return roofHeights.texture.isValid() && bouncedLight.texture.isValid();
}
} // namespace blendiny::Render
