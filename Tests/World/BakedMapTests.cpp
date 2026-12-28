#include "Common.h"

#include <blendiny/World/BakedMap.h>

#include <eacp/Core/Utils/Zip.h>

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <numeric>
#include <string_view>

using namespace nano;
using namespace blendiny;

namespace BakedMapTests
{
using FileBytes = eacp::Vector<std::uint8_t>;
using World::BakedMap;
using World::BakedMapKind;

struct Header
{
    std::string_view magic = "SKY1";
    std::uint32_t columns = 3;
    std::uint32_t rows = 2;
    float originX = -10.f;
    float originZ = 20.f;
    float cellSize = 2.5f;
    bool hasScale = false;
    float scale = 0.5f;
};

constexpr auto bouncedLightHeader = Header {.magic = "RDL1", .hasScale = true};

constexpr auto heightTexels =
    std::array<std::uint8_t, 6> {0, 51, 102, 153, 204, 255};

void addWord(FileBytes& file, std::uint32_t word)
{
    for (auto shift: {0, 8, 16, 24})
        file.add((std::uint8_t) (word >> shift));
}

void addFloat(FileBytes& file, float value)
{
    addWord(file, std::bit_cast<std::uint32_t>(value));
}

FileBytes headerBytesOf(const Header& header)
{
    auto file = FileBytes {};

    for (auto letter: header.magic)
        file.add((std::uint8_t) letter);

    addWord(file, header.columns);
    addWord(file, header.rows);
    addFloat(file, header.originX);
    addFloat(file, header.originZ);
    addFloat(file, header.cellSize);

    if (header.hasScale)
    {
        addFloat(file, header.scale);
        addWord(file, 0);
    }

    return file;
}

FileBytes fileOf(const Header& header, GameData::Bytes texels)
{
    auto file = headerBytesOf(header);

    for (auto byte: eacp::Zip::compress(texels))
        file.add(byte);

    return file;
}

FileBytes bouncedLightTexels()
{
    auto texels = FileBytes {};
    texels.resize(3 * 2 * 4);
    std::iota(texels.begin(), texels.end(), std::uint8_t {7});
    return texels;
}

std::string errorFromMap(GameData::Bytes file)
{
    return WorldTests::errorFrom([&] { BakedMap::decode(file); });
}

std::string errorWithHeader(const Header& header)
{
    auto file = fileOf(header, heightTexels);
    return errorFromMap(file);
}

int texelAt(const BakedMap& map,
            World::PointXZ point,
            int slice = 0,
            int channel = 0)
{
    auto& grid = map.grid;
    auto column = (int) ((point.x - grid.origin.x) / grid.cellSize)
                  + slice * grid.columns / grid.numSlices();
    auto row = (int) ((point.z - grid.origin.z) / grid.cellSize);

    return map
        .texels[(row * grid.columns + column) * grid.bytesPerTexel() + channel];
}

std::array<int, 4> lightAt(const BakedMap& map, World::PointXZ point, int slice)
{
    return {texelAt(map, point, slice, 0),
            texelAt(map, point, slice, 1),
            texelAt(map, point, slice, 2),
            texelAt(map, point, slice, 3)};
}

std::int64_t sumOf(const BakedMap& map)
{
    return std::accumulate(map.texels.begin(), map.texels.end(), std::int64_t {});
}

auto tHeights = test("BakedMap/decodesBothMapsOfHeights") = []
{
    for (auto [magic, kind]: {std::pair {"SKY1", BakedMapKind::RoofHeights},
                              std::pair {"SUN1", BakedMapKind::ShadowHeights}})
    {
        auto file = fileOf({.magic = magic}, heightTexels);
        auto map = BakedMap::decode(file);

        check(map.grid.kind == kind);
        check(map.grid.columns == 3 && map.grid.rows == 2);
        check(map.grid.origin == World::PointXZ {-10.f, 20.f});
        check(map.grid.cellSize == 2.5f);
        check(map.grid.extent() == World::PointXZ {7.5f, 5.f});
        check(map.grid.numSlices() == 1 && map.grid.bytesPerTexel() == 1);
        check(std::ranges::equal(map.texels, heightTexels));
    }
};

auto tBouncedLight = test("BakedMap/decodesBouncedLight") = []
{
    auto texels = bouncedLightTexels();
    auto file = fileOf(bouncedLightHeader, texels);
    auto map = BakedMap::decode(file);

    check(map.grid.kind == BakedMapKind::BouncedLight);
    check(map.grid.columns == 3 && map.grid.rows == 2);
    check(map.grid.numSlices() == 3 && map.grid.bytesPerTexel() == 4);
    check(map.grid.scale == 0.5f);
    check(std::ranges::equal(map.texels, texels));
};

auto tHeightOfTexel = test("BakedMap/heightGrowsWithTheSquareOfTheTexel") = []
{
    check(BakedMap::heightOf(0) == 0.f);
    check(WorldTests::isNear(BakedMap::heightOf(51), 24.f));
    check(WorldTests::isNear(BakedMap::heightOf(255), 600.f));
};

auto tTruncated = test("BakedMap/truncationAtAnyLengthIsAnError") = []
{
    auto lightTexels = bouncedLightTexels();

    for (auto& file:
         {fileOf({}, heightTexels), fileOf(bouncedLightHeader, lightTexels)})
        for (auto length = 0; length < file.size(); ++length)
            check(!errorFromMap({file.data(), length}).empty());
};

auto tDamagedHeader = test("BakedMap/impossibleHeaderIsAnError") = []
{
    constexpr auto notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr auto infinite = std::numeric_limits<float>::infinity();
    constexpr auto notFinite = "the header holds a number that is not finite";

    check(errorWithHeader({.magic = "SKY2"}) == "this is no baked map");
    check(errorWithHeader({.columns = 0}) == "a side cannot have 0 texels");
    check(errorWithHeader({.rows = 16385}) == "a side cannot have 16385 texels");
    check(errorWithHeader({.columns = 0x80000000u, .rows = 0x80000000u})
          == "a side cannot have 2147483648 texels");
    check(errorWithHeader({.originX = notANumber}) == notFinite);
    check(errorWithHeader({.originZ = infinite}) == notFinite);
    check(errorWithHeader({.cellSize = infinite}) == notFinite);
    check(errorWithHeader({.cellSize = 0.f}) == "the cells have no size");
    check(errorWithHeader({.cellSize = -1.f}) == "the cells have no size");

    auto uneven = bouncedLightHeader;
    uneven.columns = 4;
    check(errorWithHeader(uneven) == "the slices differ in width");

    auto unscaled = bouncedLightHeader;
    unscaled.scale = notANumber;
    check(errorWithHeader(unscaled) == notFinite);
};

auto tDamagedTexels = test("BakedMap/damagedTexelsAreAnError") = []
{
    check(errorWithHeader({.rows = 1}) == "the zlib data is longer than expected");
    check(errorWithHeader({.rows = 3}) == "the zlib data is shorter than expected");
    check(errorWithHeader({.columns = 16384, .rows = 16384})
          == "the zlib data is truncated or corrupt");

    auto withWrongChecksum = fileOf({}, heightTexels);
    withWrongChecksum.back() ^= 1;
    check(errorFromMap(withWrongChecksum)
          == "the zlib data is truncated or corrupt");

    auto withMore = fileOf({}, heightTexels);
    withMore.add(0);
    check(errorFromMap(withMore) == "there are bytes after the zlib data");
};

// The expected texels were read from the files with a separate script.
auto tEmbeddedRoofs = test("BakedMap/embeddedRoofHeightsAreWhole") = []
{
    auto map = BakedMap::embeddedRoofHeights();

    check(map.grid.columns == 2816 && map.grid.rows == 8192);
    check(map.grid.origin == World::PointXZ {-4480.f, -19200.f});
    check(map.grid.cellSize == 2.8125f);
    check(map.grid.extent() == World::PointXZ {7920.f, 23040.f});
    check(map.texels.size() == 2816 * 8192);
    check(sumOf(map) == 169945062);

    constexpr auto oneWorldTrade = World::PointXZ {-265.469f, 1439.531f};
    check(texelAt(map, oneWorldTrade) == 243);
    check(std::ranges::max(map.texels) == 243);
    check(WorldTests::isNear(BakedMap::heightOf(243), 544.858f));
};

auto tEmbeddedBounce = test("BakedMap/embeddedBouncedLightIsWhole") = []
{
    using Light = std::array<int, 4>;
    auto map = BakedMap::embeddedBouncedLight();

    check(map.grid.columns == 2817 && map.grid.rows == 2731);
    check(map.grid.origin == World::PointXZ {-4480.f, -19200.f});
    check(map.grid.cellSize == 8.4375f);
    check(WorldTests::isNear(map.grid.scale, 0.105f, 1.0e-6f));
    check(map.texels.size() == 2817 * 2731 * 4);
    check(sumOf(map) == 121003961);

    constexpr auto midtown = World::PointXZ {-172.656f, -6337.031f};
    check(lightAt(map, midtown, 0) == Light {154, 69, 25, 50});
    check(lightAt(map, midtown, 1) == Light {102, 40, 13, 46});
    check(lightAt(map, midtown, 2) == Light {5, 0, 2, 1});
};
} // namespace BakedMapTests
