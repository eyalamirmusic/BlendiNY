#include <blendiny/Render/BakedLight.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <numeric>

using namespace nano;

namespace BakedLightTests
{
using namespace blendiny::Render;
using blendiny::World::BakedMap;
using blendiny::World::BakedMapKind;
using LevelBytes = eacp::Vector<std::uint8_t>;

BakedMap mapOf(BakedMapKind kind, int columns, int rows)
{
    auto map = BakedMap {.grid = {.kind = kind,
                                  .columns = columns,
                                  .rows = rows,
                                  .origin = {-10.f, 20.f},
                                  .cellSize = 2.5f}};

    map.texels.resize(columns * rows * map.grid.bytesPerTexel());
    std::iota(map.texels.begin(), map.texels.end(), std::uint8_t {1});
    return map;
}

BakedMap smallRoofs()
{
    auto map = mapOf(BakedMapKind::RoofHeights, 4, 2);
    constexpr auto texels =
        std::array<std::uint8_t, 8> {0, 100, 8, 8, 200, 101, 8, 9};

    std::ranges::copy(texels, map.texels.begin());
    return map;
}

std::int64_t sumOf(const LevelBytes& level)
{
    return std::accumulate(level.begin(), level.end(), std::int64_t {});
}

int extentAt(int extent, int level)
{
    return std::max(1, extent >> level);
}

void checkSameLevels(const BakedMapTexture& uploaded, const BakedMapLevels& levels)
{
    check(uploaded.texture.isValid());
    check(uploaded.sampler.isValid());
    check(uploaded.texture.width() == levels.grid.columns);
    check(uploaded.texture.height() == levels.grid.rows);
    check(uploaded.texture.mipLevels() == levels.chain.levelCount());

    for (auto level = 0; level < uploaded.texture.mipLevels(); ++level)
    {
        auto& expected = levels.chain.levels[level];
        auto found = LevelBytes {};
        found.resize(expected.size());
        uploaded.texture.readSubresource(eacp::GPU::TextureRegion::wholeLevel(level),
                                         found.data());

        check(std::ranges::equal(found, expected));
    }
}

auto tHalving = test("BakedLight/levelsOfHeightsAverageFourTexels") = []
{
    auto levels = BakedMapLevels {smallRoofs()};

    check(levels.chain.levelCount() == 3);
    check(levels.chain.levels[0].size() == 8);
    check(std::ranges::equal(levels.chain.levels[1],
                             std::array<std::uint8_t, 2> {100, 8}));
    check(std::ranges::equal(levels.chain.levels[2],
                             std::array<std::uint8_t, 1> {54}));
};

auto tSingleLevel = test("BakedLight/bouncedLightHasOneLevel") = []
{
    auto map = mapOf(BakedMapKind::BouncedLight, 6, 2);
    auto levels = BakedMapLevels {map};

    check(levels.chain.levelCount() == 1);
    check(std::ranges::equal(levels.chain.levels[0], map.texels));
};

// The expected sums were worked out with a separate script.
auto tEmbeddedLevels = test("BakedLight/embeddedHeightsHaveEveryLevel") = []
{
    auto light = BakedLightLevels::embedded();
    auto& levels = light.roofHeights.chain.levels;
    constexpr auto sums = std::array<std::int64_t, 14> {169945062,
                                                        42558837,
                                                        10669892,
                                                        2677115,
                                                        672126,
                                                        168817,
                                                        42409,
                                                        10659,
                                                        2683,
                                                        676,
                                                        167,
                                                        43,
                                                        22,
                                                        11};

    check(levels.size() == (int) sums.size());

    for (auto level = 0; level < levels.size(); ++level)
    {
        check(levels[level].size() == extentAt(2816, level) * extentAt(8192, level));
        check(sumOf(levels[level]) == sums[level]);
    }

    check(light.bouncedLight.chain.levelCount() == 1);
};

auto tUpload = test("BakedLight/texturesHoldTheEmbeddedMaps") = []
{
    if (!eacp::GPU::Device::shared().isValid())
    {
        std::puts("SKIPPED: no GPU");
        return;
    }

    auto levels = BakedLightLevels::embedded();
    auto light = BakedLight {levels};

    check(light.isValid());
    checkSameLevels(light.roofHeights, levels.roofHeights);
    checkSameLevels(light.bouncedLight, levels.bouncedLight);
};
} // namespace BakedLightTests
