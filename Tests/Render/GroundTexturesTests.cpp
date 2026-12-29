#include <blendiny/GameData/GameData.h>
#include <blendiny/Render/GroundTextures.h>

#include <eacp/Graphics/Image/Image.h>
#include <eacp/TestSupport/GPUReadback.h>

#include <NanoTest/NanoTest.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace GroundTexturesTests
{
using namespace nano;
using namespace blendiny::Render;
using eacp::GPU::MipChain;
using eacp::GPU::TextureFormat;
using LinearColour = std::array<double, 3>;
using TexelBytes = eacp::Vector<std::uint8_t>;

namespace
{
constexpr auto numLevels = 11;
constexpr auto bytesPerTexel = 4;

constexpr auto documentedCobbles = LinearColour {0.232, 0.203, 0.146};
constexpr auto documentedSlab = LinearColour {0.297, 0.234, 0.177};
constexpr auto documentedAsphalt = LinearColour {0.241, 0.225, 0.211};
constexpr auto documentedGrass = LinearColour {0.158, 0.119, 0.048};

double linearFromByte(std::uint8_t byte)
{
    auto encoded = byte / 255.0;
    return encoded <= 0.04045 ? encoded / 12.92
                              : std::pow((encoded + 0.055) / 1.055, 2.4);
}

LinearColour linearMeanOf(const TexelBytes& texels)
{
    auto mean = LinearColour {};
    auto count = texels.size() / bytesPerTexel;

    for (auto texel = 0; texel < count; ++texel)
        for (auto channel = 0; channel < 3; ++channel)
            mean[channel] += linearFromByte(texels[texel * bytesPerTexel + channel]);

    for (auto& channel: mean)
        channel /= count;

    return mean;
}

void checkWithin(const LinearColour& actual,
                 const LinearColour& expected,
                 double share)
{
    for (auto channel = 0; channel < 3; ++channel)
        check(std::abs(actual[channel] - expected[channel])
              <= expected[channel] * share);
}

void checkSize(const char* name)
{
    auto file = blendiny::GameData::get(name);
    auto image = eacp::Graphics::Image::decode(file.data(), (int) file.size());

    check(image.width() == 1024, name);
    check(image.height() == 1024, name);
}

const GroundTextureLevels& embeddedLevels()
{
    static const auto levels = GroundTextureLevels::embedded();
    return levels;
}

void checkTexture(const eacp::GPU::Texture& texture,
                  const MipChain& chain,
                  TextureFormat format)
{
    check(texture.format() == format);
    check(texture.mipLevels() == chain.levelCount());

    for (auto level: {0, chain.levelCount() - 1})
    {
        auto texels = eacp::Testing::readLevel(texture, level);
        auto& expected = chain.levels[level];

        check(texels.size() * bytesPerTexel == expected.size());
        check(std::memcmp(texels.data(), expected.data(), expected.size()) == 0);
    }
}
} // namespace

auto tScanSizes = test("GroundTextures/scansAre1024Square") = []
{
    checkSize("data/greene-street-pave.jpg");
    checkSize("data/greene-street-slab.jpg");
    checkSize("data/greene-street-normal.jpg");
    checkSize("data/greene-street-aoh.jpg");
};

auto tScanMeans = test("GroundTextures/coloursHaveTheOriginalsMeans") = []
{
    auto& levels = embeddedLevels();

    checkWithin(linearMeanOf(levels.srgbCobbles.levels[0]), documentedCobbles, 0.1);
    checkWithin(linearMeanOf(levels.srgbSlab.levels[0]), documentedSlab, 0.1);
    checkWithin(linearMeanOf(levels.srgbAsphalt.levels[0]), documentedAsphalt, 0.1);
    checkWithin(linearMeanOf(levels.srgbGrass.levels[0]), documentedGrass, 0.02);
};

auto tScanLastLevel = test("GroundTextures/lastLevelIsTheMeanInLinearLight") = []
{
    for (auto* chain: {&embeddedLevels().srgbCobbles,
                       &embeddedLevels().srgbSlab,
                       &embeddedLevels().srgbAsphalt,
                       &embeddedLevels().srgbGrass})
    {
        check(chain->levelCount() == numLevels);

        auto& last = chain->levels[numLevels - 1];
        check(last.size() == bytesPerTexel);
        checkWithin(linearMeanOf(last), linearMeanOf(chain->levels[0]), 0.03);
    }
};

auto tScanNormals = test("GroundTextures/normalsPointOutOfTheGround") = []
{
    for (auto* chain: {&embeddedLevels().cobbleNormals,
                       &embeddedLevels().asphaltNormals,
                       &embeddedLevels().grassNormals})
    {
        auto& mean = chain->levels[chain->levelCount() - 1];

        check(std::abs(mean[0] - 128) < 8);
        check(std::abs(mean[1] - 128) < 8);
        check(mean[2] > 200);
    }
};

auto tScanRows = test("GroundTextures/rowsStartAtTheBottomOfThePicture") = []
{
    auto file = blendiny::GameData::get("data/greene-street-pave.jpg");
    auto image = eacp::Graphics::Image::decode(
        file.data(), (int) file.size(), {.rawData = true});

    constexpr auto rowBytes = groundScanSize * bytesPerTexel;
    auto* bottomRow = image.pixels().data() + (groundScanSize - 1) * rowBytes;
    auto& texels = embeddedLevels().srgbCobbles.levels[0];

    check(std::memcmp(texels.data(), bottomRow, rowBytes) == 0);
};

auto tScanUpload = test("GroundTextures/texturesHoldEveryLevel") = []
{
    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("SKIPPED: no GPU");
        return;
    }

    auto& levels = embeddedLevels();
    auto textures = GroundTextures {levels};

    check(textures.isValid());
    checkTexture(
        textures.linearCobbles, levels.srgbCobbles, TextureFormat::RGBA8UnormSrgb);
    checkTexture(
        textures.linearSlab, levels.srgbSlab, TextureFormat::RGBA8UnormSrgb);
    checkTexture(
        textures.linearAsphalt, levels.srgbAsphalt, TextureFormat::RGBA8UnormSrgb);
    checkTexture(
        textures.linearGrass, levels.srgbGrass, TextureFormat::RGBA8UnormSrgb);
    checkTexture(
        textures.grassNormals, levels.grassNormals, TextureFormat::RGBA8Unorm);
    checkTexture(
        textures.asphaltNormals, levels.asphaltNormals, TextureFormat::RGBA8Unorm);
    checkTexture(
        textures.cobbleNormals, levels.cobbleNormals, TextureFormat::RGBA8Unorm);
    checkTexture(
        textures.cobbleProfile, levels.cobbleProfile, TextureFormat::RGBA8Unorm);
};
} // namespace GroundTexturesTests
