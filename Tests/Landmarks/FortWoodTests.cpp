#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/HuntPedestal.h>
#include <blendiny/Landmarks/LandmarkEntries.h>
#include <blendiny/Landmarks/LibertyFigure.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/World/TileArchive.h>

#include <EACPModels/Maths/Bounds.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace FortWoodTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

constexpr auto fortBin = 1000002;

bool isTheFort(const World::Building& building)
{
    return building.bin == fortBin;
}

bool hasTheFort(const World::Tile& tile)
{
    return std::ranges::any_of(tile.buildings, isTheFort);
}

struct Island
{
    Island()
        : tiles(World::TileArchive::embedded().loadAll())
    {
        check(std::ranges::count_if(tiles, hasTheFort) == 1);
        tile = *std::ranges::find_if(tiles, hasTheFort);

        tiles.eraseIf(
            [&](auto& other)
            {
                return std::abs(other.key.i - tile.key.i) > 1
                       || std::abs(other.key.j - tile.key.j) > 1;
            });
    }

    City::TileMeshes drawn() const
    {
        return City::meshesOf(
            {tile, {}, {}}, terrain, City::BuildingColours::embedded());
    }

    Landmarks::Landmark fort = Landmarks::fortWood();
    World::Terrain terrain = World::Terrain::embedded();
    float base = terrain.heightAt(fort.frame.centre);

    // With those around it.
    eacp::Vector<World::Tile> tiles;
    World::Tile tile;
};

const Island& island()
{
    static const auto shared = Island {};
    return shared;
}

Shapes::RoofDetailMesh meshOf(const Landmarks::Landmark& fort)
{
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, fort, island().terrain);
    return mesh;
}

float topOf(const Shapes::RoofDetailMesh& mesh)
{
    auto bounds = EACPModels::Bounds {};

    for (auto& vertex: mesh.vertices)
        bounds.include(vertex.position);

    return bounds.maximum.y - island().base;
}

auto tFortHeights = test("FortWood/thePedestalEndsAtTheStatuesFeet") = []
{
    auto& fort = island().fort;
    check(fort.tiers.size() == 1);
    check(fort.tiers[0].top == Landmarks::HuntPedestal::foot);

    auto statue = Landmarks::Landmark {};
    Landmarks::addLibertyFigure(statue);
    auto withoutStatue = fort;
    withoutStatue.solids.resize(fort.solids.size() - statue.solids.size());

    auto pedestal = meshOf(withoutStatue);
    check(std::abs(topOf(pedestal) - 46.95f) < 0.001f);
    check(std::abs(topOf(pedestal) - Landmarks::LibertyFigure::foot) < 0.02f);
    check(pedestal.indices.size() / 3 < 20'000);
};

auto tTorchHeight = test("FortWood/theTorchEndsAtTheStatuesFullHeight") = []
{ check(std::abs(topOf(meshOf(island().fort)) - 92.99f) < 0.01f); };

auto tOldBlock = test("FortWood/nothingIsLeftOfTheSurveyedBlock") = []
{
    auto surveyed = *std::ranges::find_if(island().tile.buildings, isTheFort);
    auto footprint = Movement::Footprint {surveyed};
    check(surveyed.height > 30.f);

    auto numAboveTheFort = 0;
    auto numOfTheFort = 0;

    for (auto& vertex: island().drawn().walls.vertices)
    {
        auto [x, y, z] = vertex.position;

        if (footprint.contains({x, z}))
        {
            ++numOfTheFort;
            numAboveTheFort +=
                y - island().base > Landmarks::HuntPedestal::foot + 0.01f;
        }
    }

    check(numOfTheFort > 0);
    check(numAboveTheFort == 0);
};

auto tNeighbours = test("FortWood/noOtherBuildingStandsInTheFort") = []
{
    auto fort = World::Building {};

    for (auto corner: island().fort.tiers[0].outline)
        fort.outline.add(island().fort.frame.toWorld(corner));

    auto footprint = Movement::Footprint {fort};
    auto numInside = 0;

    for (auto& tile: island().tiles)
        for (auto& building: tile.buildings)
            if (!isTheFort(building))
                numInside += std::ranges::any_of(
                    building.outline,
                    [&](PointXZ corner) { return footprint.contains(corner); });

    check(numInside == 0);
};

auto tGround = test("FortWood/itStandsOnTheIslandWithoutAGap") = []
{
    auto ground = Movement::GroundLevels {island().tiles};
    auto walls = island().drawn().walls;
    auto numHanging = 0;
    auto numWithoutGround = 0;

    auto groundAt = [&](PointXZ point)
    {
        auto level = ground.levelAt(point);
        numWithoutGround += !level;
        return island().terrain.heightAt(point) + (level ? level->level : 0.f);
    };

    for (auto corner: island().fort.tiers[0].outline)
    {
        auto point = island().fort.frame.toWorld(corner);
        auto lowest = groundAt(point) + 1.f;

        for (auto& vertex: walls.vertices)
            if (std::hypot(vertex.position.x - point.x, vertex.position.z - point.z)
                < 0.01f)
                lowest = std::min(lowest, vertex.position.y);

        numHanging += lowest > groundAt(point) + 0.001f;
    }

    check(numWithoutGround == 0);
    check(numHanging == 0);

    constexpr auto depthOfTheStairs = 0.41f;
    constexpr auto highestThreshold = 0.25f;

    for (auto x: {-3.f, 0.f, 2.7f})
        for (auto z: {-39.5f, -38.7f, -33.f})
        {
            auto height =
                groundAt(island().fort.frame.toWorld({x, z})) - island().base;
            check(height > -depthOfTheStairs);
            check(height < highestThreshold);
        }
};
} // namespace FortWoodTests
