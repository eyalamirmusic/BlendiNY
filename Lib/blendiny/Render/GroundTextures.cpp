#include "GroundTextures.h"

#include "CityCastings.h"
#include "ScanLevels.h"

#include <string>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto colourScanFormat = TextureFormat::RGBA8UnormSrgb;
constexpr auto numberScanFormat = TextureFormat::RGBA8Unorm;

MipChain groundScanLevels(const std::string& name, TextureFormat format)
{
    return embeddedScanLevels(name, groundScanSize, format);
}

Texture uploadedGroundScan(const MipChain& chain,
                           TextureFormat format,
                           int size = groundScanSize)
{
    const auto descriptor = TextureDescriptor {.width = size,
                                               .height = size,
                                               .format = format,
                                               .mipLevels = chain.levelCount()};

    auto levels = eacp::Vector<TextureSubresource> {};

    for (auto level = 0; level < chain.levelCount(); ++level)
        levels.add({.level = level, .pixels = chain.level(level)});

    return Device::shared().makeTextureFromSubresources(descriptor, levels);
}

Sampler groundScanSampler()
{
    auto descriptor = SamplerDescriptor {};
    descriptor.addressU = SamplerAddressMode::Repeat;
    descriptor.addressV = SamplerAddressMode::Repeat;
    descriptor.minFilter = SamplerFilter::Linear;
    descriptor.magFilter = SamplerFilter::Linear;
    descriptor.mipFilter = SamplerMipFilter::Linear;
    descriptor.maxAnisotropy = 16;

    return Device::shared().makeSampler(descriptor);
}
} // namespace

GroundTextureLevels GroundTextureLevels::embedded()
{
    return {
        .srgbCobbles =
            groundScanLevels("data/greene-street-pave.jpg", colourScanFormat),
        .srgbSlab =
            groundScanLevels("data/greene-street-slab.jpg", colourScanFormat),
        .srgbAsphalt =
            groundScanLevels("data/city-pave-asphalt-diff.webp", colourScanFormat),
        .srgbGrass =
            groundScanLevels("data/city-pave-grass-diff.webp", colourScanFormat),
        .asphaltNormals = embeddedScanLevels("data/city-pave-asphalt-nor_gl.webp",
                                             asphaltNormalsSize,
                                             numberScanFormat),
        .grassNormals = embeddedScanLevels(
            "data/city-pave-grass-nor_gl.webp", grassNormalsSize, numberScanFormat),
        .cobbleNormals =
            groundScanLevels("data/greene-street-normal.jpg", numberScanFormat),
        .cobbleProfile =
            groundScanLevels("data/greene-street-aoh.jpg", numberScanFormat),
        .cityCastings = cityCastingLevels()};
}

GroundTextures::GroundTextures(const GroundTextureLevels& levels)
    : linearCobbles(uploadedGroundScan(levels.srgbCobbles, colourScanFormat))
    , linearSlab(uploadedGroundScan(levels.srgbSlab, colourScanFormat))
    , linearAsphalt(uploadedGroundScan(levels.srgbAsphalt, colourScanFormat))
    , linearGrass(uploadedGroundScan(levels.srgbGrass, colourScanFormat))
    , asphaltNormals(uploadedGroundScan(
          levels.asphaltNormals, numberScanFormat, asphaltNormalsSize))
    , grassNormals(uploadedGroundScan(
          levels.grassNormals, numberScanFormat, grassNormalsSize))
    , cobbleNormals(uploadedGroundScan(levels.cobbleNormals, numberScanFormat))
    , cobbleProfile(uploadedGroundScan(levels.cobbleProfile, numberScanFormat))
    , cityCastings(uploadedGroundScan(
          levels.cityCastings, numberScanFormat, cityCastingAtlasSize))
    , sampler(groundScanSampler())
{
}

bool GroundTextures::isValid() const
{
    return linearCobbles.isValid() && linearSlab.isValid() && linearAsphalt.isValid()
           && linearGrass.isValid() && asphaltNormals.isValid()
           && grassNormals.isValid() && cobbleNormals.isValid()
           && cobbleProfile.isValid() && cityCastings.isValid() && sampler.isValid();
}
} // namespace blendiny::Render
