#include <blendiny/City/CityCovers.h>
#include <blendiny/Shapes/RoadwayMap.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <cstdio>

namespace CityCoversTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;
using World::Surface;

namespace
{
World::GroundLayer
    rectangle(Surface surface, float left, float top, float right, float bottom)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};
    return layer;
}

// A road over the whole tile, but for a sidewalk with a kerb along its west side.
World::Tile roadBesideSidewalk()
{
    constexpr auto kerb = 10.f;
    auto tile = World::Tile {};
    tile.ground.add(rectangle(Surface::Asphalt, kerb, 0.f, 160.f, 160.f));

    auto sidewalk = rectangle(Surface::Flags, 0.f, 0.f, kerb, 160.f);
    sidewalk.skirtIndices = {1, 2};
    tile.ground.add(sidewalk);
    return tile;
}

eacp::Vector<PointXZ> middlesOf(const World::Tile& tile)
{
    auto covers = Render::CellCovers {};
    auto middles = eacp::Vector<PointXZ> {};

    for (auto cell: City::cityCoversOf(tile, covers))
    {
        auto middle = covers.coverIn(cell).value().middle;
        middles.add({middle.x, middle.y});
    }

    return middles;
}
} // namespace

auto tClear = test("CityCovers/keepClearOfKerbsAndTileBorders") = []
{
    auto middles = middlesOf(roadBesideSidewalk());

    // 218 cells, of which 60% have one.
    check(middles.size() > 100);
    check(middles.size() < 150);

    for (auto [x, z]: middles)
    {
        check(x > 10.f + 0.786f);
        check(x < 159.35f && z > 0.65f && z < 159.35f);
    }
};

auto tNoKerbs = test("CityCovers/needAStreetWithSidewalks") = []
{
    auto tile = roadBesideSidewalk();
    tile.ground.back().skirtIndices.clear();
    check(middlesOf(tile).empty());
};

auto tCobbles = test("CityCovers/leaveCobblesAlone") = []
{
    auto tile = roadBesideSidewalk();
    tile.ground.front().isCobbled = true;
    check(middlesOf(tile).empty());
};

auto tHighways = test("CityCovers/keepOffHighwayLanes") = []
{
    auto tile = roadBesideSidewalk();
    tile.roadMarkings.add({.type = World::MarkingType::SolidLine,
                           .centre = {80.f, 80.f},
                           .yaw = 0.f,
                           .length = 60.f,
                           .width = 0.1f});
    auto middles = middlesOf(tile);

    check(middles.size() < middlesOf(roadBesideSidewalk()).size());

    for (auto [x, z]: middles)
        check(std::abs(x - 80.f) >= 3.39f || std::abs(z - 80.f) >= 36.48f);
};

auto tCity = test("CityCovers/wholeCityHasThemOnAsphaltOnly") = []
{
    auto covers = Render::CellCovers {};
    auto numCovers = 0;

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        auto asphalt = Shapes::RoadwayMap {tile, false};
        auto origin = tile.key.origin();

        for (auto cell: City::cityCoversOf(tile, covers))
        {
            auto middle = covers.coverIn(cell).value().middle;
            check(asphalt.contains({middle.x - origin.x, middle.y - origin.z}));
            ++numCovers;
        }
    }

    std::printf("%d iron covers in the city's roads\n", numCovers);
    check(numCovers > 20000);
};
} // namespace CityCoversTests
