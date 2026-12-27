#include "Common.h"

#include <blendiny/World/TileArchive.h>

using namespace nano;
using namespace blendiny::World;

namespace TileArchiveTests
{
std::string errorFromIndex(std::string_view json)
{
    static constexpr std::uint8_t tenBytes[10] = {};

    return WorldTests::errorFrom([&] { TileArchive {json, tenBytes}; });
}

auto tIndex = test("TileArchive/indexCoversTheWholePack") = []
{
    auto archive = TileArchive::embedded();
    auto keys = archive.keys();
    auto totalLength = 0;

    for (auto key: keys)
        totalLength += archive.range(key).length;

    check(keys.size() == 2959);
    check(totalLength == 20148447);
};

auto tRanges = test("TileArchive/findsTilesByKey") = []
{
    auto archive = TileArchive::embedded();

    check(archive.range({-5, 2}) == PackedRange {0, 9722});
    check(archive.range({4, 4}) == PackedRange {9722, 15673});
};

auto tKeyNames = test("TileArchive/keysRoundTripThroughTheirNames") = []
{
    check(TileKey::parse("-5_2") == TileKey {-5, 2});
    check(TileKey {-5, 2}.name() == "-5_2");
    check(TileKey {-5, 2}.origin() == PointXZ {-800.f, 320.f});

    for (auto malformed: {"", "5", "5_", "_5", "a_b", "1_2_3"})
        check(!TileKey::parse(malformed));
};

auto tUnknownTile = test("TileArchive/unknownTileIsNamedInTheError") = []
{
    auto archive = TileArchive::embedded();

    check(WorldTests::errorFrom([&] { archive.load({1000, -7}); })
          == "there is no tile 1000_-7");
};

auto tBadRanges = test("TileArchive/rangesOutsideThePackAreErrors") = []
{
    check(errorFromIndex(R"({"1_2":[0,10]})").empty());

    for (auto range: {"[0,11]", "[11,0]", "[-1,5]", "[5,-1]", "[2147483647,2]"})
        check(errorFromIndex(std::string {R"({"1_2":)"} + range + "}")
              == "world index: tile 1_2: the range lies outside the pack");
};

auto tBadIndex = test("TileArchive/aMalformedIndexIsAnError") = []
{
    for (auto json: {"", "[]", R"({"x":[0,1]})", R"({"1_2":[0]})", R"({"1_2":[0,)"})
        check(errorFromIndex(json).starts_with("world index: "));
};

auto tLoadAllError = test("TileArchive/loadAllReportsABrokenTile") = []
{
    static constexpr std::uint8_t zeros[64] = {};
    auto archive = TileArchive {R"({"1_2":[0,64]})", zeros};

    check(WorldTests::errorFrom([&] { archive.loadAll(); })
          == "tile 1_2: not a plain gzip member");
};
} // namespace TileArchiveTests
