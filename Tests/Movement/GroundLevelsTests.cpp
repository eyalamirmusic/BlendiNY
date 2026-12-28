#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <stdexcept>

using namespace nano;
using namespace blendiny::Movement;
using blendiny::World::GroundLayer;
using blendiny::World::PointXZ;
using blendiny::World::Tile;
using blendiny::World::TileArchive;
using blendiny::World::TileKey;

namespace GroundLevelsTests
{
constexpr auto road = GroundLevel {0, -0.145f};
constexpr auto pavement = GroundLevel {1, 0.f};
constexpr auto baseLand = GroundLevel {2, -0.19f};
constexpr auto water = GroundLevel {6, -0.135f};

// Two triangles sharing the diagonal from `lowest` to `highest`.
GroundLayer rectangle(int surface, PointXZ lowest, PointXZ highest)
{
    auto layer = GroundLayer {};
    layer.surface = surface;
    layer.points = {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

Tile tileOf(TileKey key, eacp::Vector<GroundLayer> ground)
{
    auto tile = Tile {};
    tile.key = key;
    tile.ground = std::move(ground);
    return tile;
}

GroundLevels levelsOf(TileKey key, eacp::Vector<GroundLayer> ground)
{
    return GroundLevels {{tileOf(key, std::move(ground))}};
}

auto tRealCity = test("GroundLevels/realCityMatchesTheReferencePoints") = []
{
    auto levels = GroundLevels {TileArchive::embedded().loadAll()};

    check(levels.levelAt({-591.257f, -7024.59f}) == road);
    check(levels.levelAt({-900.f, -6300.f}) == water);
    check(!levels.levelAt({0.f, 3000.f}));
};

auto tSharedEdge = test("GroundLevels/sharedEdgeHasNoGap") = []
{
    auto lowest = PointXZ {3.17f, 5.03f};
    auto highest = PointXZ {151.91f, 98.77f};
    auto levels = levelsOf({-3, -40}, {rectangle(0, lowest, highest)});
    auto origin = TileKey {-3, -40}.origin();
    auto numMissing = 0;

    for (auto step = 1; step < 10000; ++step)
    {
        auto along = (float) step / 10000.f;
        auto x = origin.x + lowest.x + along * (highest.x - lowest.x);
        auto z = origin.z + lowest.z + along * (highest.z - lowest.z);
        numMissing += levels.levelAt({x, z}) == road ? 0 : 1;
    }

    check(numMissing == 0);
};

auto tHighest = test("GroundLevels/highestLayerWinsInEitherOrder") = []
{
    auto wide = rectangle(2, {0.f, 0.f}, {160.f, 160.f});
    auto narrow = rectangle(1, {40.f, 40.f}, {60.f, 60.f});

    for (auto& levels: {levelsOf({}, {wide, narrow}), levelsOf({}, {narrow, wide})})
    {
        check(levels.levelAt({50.f, 45.f}) == pavement);
        check(levels.levelAt({30.f, 45.f}) == baseLand);
    }
};

auto tNoGround = test("GroundLevels/noGroundGivesNothing") = []
{
    auto empty = levelsOf({}, {});
    check(!empty.levelAt({80.f, 80.f}));
    check(!GroundLevels {{}}.levelAt({80.f, 80.f}));

    auto partial = levelsOf({}, {rectangle(0, {10.f, 10.f}, {20.f, 20.f})});
    check(partial.levelAt({15.f, 12.f}) == road);
    check(!partial.levelAt({20.1f, 12.f}));
    check(!partial.levelAt({175.f, 12.f}));
};

auto tTileEdges = test("GroundLevels/neighbouringTilesMeetWithoutAGap") = []
{
    auto whole = [](int surface)
    { return rectangle(surface, {0.f, 0.f}, {160.f, 160.f}); };

    auto levels =
        GroundLevels {{tileOf({-1, -1}, {whole(0)}), tileOf({0, -1}, {whole(1)})}};

    check(levels.levelAt({-0.001f, -80.f}) == road);
    check(levels.levelAt({0.f, -80.f}) == pavement);
    check(levels.levelAt({-160.f, -160.f}) == road);
    check(!levels.levelAt({-160.01f, -80.f}));
    check(!levels.levelAt({-80.f, 0.f}));
};

auto tSameKey = test("GroundLevels/tilesSharingAKeyAreCombined") = []
{
    auto levels =
        GroundLevels {{tileOf({}, {rectangle(2, {0.f, 0.f}, {160.f, 160.f})}),
                       tileOf({}, {}),
                       tileOf({}, {rectangle(1, {40.f, 40.f}, {60.f, 60.f})})}};

    check(levels.levelAt({50.f, 45.f}) == pavement);
    check(levels.levelAt({30.f, 45.f}) == baseLand);
};

auto tWinding = test("GroundLevels/eitherWindingIsGround") = []
{
    auto reversed = rectangle(0, {10.f, 10.f}, {20.f, 20.f});
    reversed.triangleIndices = {0, 1, 2, 0, 2, 3};
    auto levels = levelsOf({}, {reversed});

    check(levels.levelAt({18.f, 12.f}) == road);
    check(levels.levelAt({12.f, 18.f}) == road);
    check(!levels.levelAt({9.f, 12.f}));
};

auto tUnknownSurface = test("GroundLevels/unknownSurfaceIsAnError") = []
{
    auto threw = false;

    try
    {
        levelsOf({}, {rectangle(12, {0.f, 0.f}, {1.f, 1.f})});
    }
    catch (const std::out_of_range&)
    {
        threw = true;
    }

    check(threw);
};
} // namespace GroundLevelsTests
