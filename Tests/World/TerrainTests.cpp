#include "Common.h"

#include <blendiny/World/Terrain.h>

#include <limits>

using namespace nano;
using namespace blendiny;

namespace TerrainTests
{
std::string errorFromRelief(GameData::Bytes relief)
{
    return WorldTests::errorFrom([&] { World::Terrain {relief}; });
}

auto tHeader = test("Terrain/readsTheGrid") = []
{
    auto terrain = World::Terrain::embedded();

    check(terrain.origin() == World::PointXZ {-4480.f, -19200.f});
    check(terrain.spacing() == 16.f);
    check(terrain.numColumns() == 481);
    check(terrain.numRows() == 1541);
};

auto tHeights = test("Terrain/interpolatesWithinEachTriangle") = []
{
    auto terrain = World::Terrain::embedded();

    check(WorldTests::isNear(terrain.heightAt({0.f, 0.f}), 6.40f));

    // This cell's corners are 5.23, 7.26, 5.42 and 7.28 m.
    check(WorldTests::isNear(terrain.heightAt({1712.f, 2128.f}), 5.23f));
    check(WorldTests::isNear(terrain.heightAt({1720.f, 2132.f}), 6.2925f));
    check(WorldTests::isNear(terrain.heightAt({1724.f, 2136.f}), 6.805f));
};

auto tOutside = test("Terrain/isZeroOutsideTheGrid") = []
{
    auto terrain = World::Terrain::embedded();
    auto notANumber = std::numeric_limits<float>::quiet_NaN();
    auto infinity = std::numeric_limits<float>::infinity();

    check(terrain.heightAt({-4481.f, 0.f}) == 0.f);
    check(terrain.heightAt({3200.f, 0.f}) == 0.f);
    check(terrain.heightAt({0.f, -19201.f}) == 0.f);
    check(terrain.heightAt({0.f, 5440.f}) == 0.f);
    check(terrain.heightAt({notANumber, 0.f}) == 0.f);
    check(terrain.heightAt({0.f, infinity}) == 0.f);
};

auto tMalformed = test("Terrain/malformedReliefIsAnError") = []
{
    auto relief = GameData::get("data/relief.bin");
    auto* data = relief.data();

    check(errorFromRelief({data, 23}) == "relief.bin is truncated");
    check(errorFromRelief({data + 4, relief.size() - 4})
          == "relief.bin does not start with CNY1");
    check(errorFromRelief({data, relief.size() - 1})
          == "relief.bin's size does not match its grid");
    check(errorFromRelief({data, relief.size() - 2})
          == "relief.bin's size does not match its grid");
    check(errorFromRelief({data, 24})
          == "relief.bin's size does not match its grid");
};
} // namespace TerrainTests
