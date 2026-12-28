#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <span>

namespace KeptBuildingsTests
{
using namespace nano;
using namespace blendiny;
using Landmarks::Landmark;

constexpr auto towerBin = 5;
constexpr auto towerMiddle = World::PointXZ {-1010.f, -4210.f};

Landmark signOnTheTower()
{
    auto sign = Landmarks::Screen {
        .picture = {.pattern = Shapes::ScreenPattern::blocks,
                    .colours = {{{10, 20, 30}, {240, 90, 20}, {250, 240, 200}}}},
        .middle = {0.f, 20.f, 10.4f},
        .width = 12.f,
        .height = 8.f};

    auto landmark = Landmark {};
    landmark.name = "A sign";
    landmark.bins = {towerBin};
    landmark.keepsBuilding = true;
    landmark.frame = {towerMiddle};
    landmark.solids = {{.shape = sign, .colour = {40, 40, 44}}};
    return landmark;
}

const Landmark* keptTower(int bin)
{
    static const auto landmark = signOnTheTower();
    return bin == towerBin ? &landmark : nullptr;
}

const Landmark* replacedTower(int bin)
{
    static const auto landmark = []
    {
        auto replacing = signOnTheTower();
        replacing.keepsBuilding = false;
        return replacing;
    }();

    return bin == towerBin ? &landmark : nullptr;
}

const Landmark* noLandmark(int)
{
    return nullptr;
}

World::Tile tileWithTower()
{
    auto [x, z] = towerMiddle;
    auto building = World::Building {};
    building.bin = towerBin;
    building.type = 1;
    building.height = 40.f;
    building.groundStoreyHeight = 4.f;
    building.floors = 10;
    building.outline = {{x - 10.f, z - 10.f},
                        {x + 10.f, z - 10.f},
                        {x + 10.f, z + 10.f},
                        {x - 10.f, z + 10.f}};
    building.edgeStreets = {-1, -1, -1, -1};

    auto tile = World::Tile {};
    tile.buildings.add(building);
    return tile;
}

City::TileMeshes build(Landmarks::LandmarkFinder landmarkWith)
{
    return City::meshesOf({tileWithTower(), {}, {}},
                          World::Terrain::embedded(),
                          City::BuildingColours::embedded(),
                          landmarkWith);
}

// Every byte, for vertices and records without padding.
template <typename Value>
bool areSame(const eacp::Vector<Value>& a, const eacp::Vector<Value>& b)
{
    return std::ranges::equal(std::as_bytes(std::span {a}),
                              std::as_bytes(std::span {b}));
}

auto tWalls = test("KeptBuildings/keepWallsRoofAndRoofDetails") = []
{
    auto kept = build(keptTower);
    auto plain = build(noLandmark);

    check(!plain.walls.vertices.empty());
    check(areSame(kept.walls.vertices, plain.walls.vertices));
    check(areSame(kept.walls.indices, plain.walls.indices));
    check(areSame(kept.walls.walls, plain.walls.walls));
    check(areSame(kept.walls.buildings, plain.walls.buildings));
    check(!plain.roofDetails.joinedParapets.empty()
          || !plain.roofDetails.openParapets.empty());
    check(
        areSame(kept.roofDetails.joinedParapets, plain.roofDetails.joinedParapets));
    check(areSame(kept.roofDetails.openParapets, plain.roofDetails.openParapets));

    // The sign's case comes after the roof.
    auto& vertices = plain.groundAndRoofs.vertices;
    auto& withCase = kept.groundAndRoofs.vertices;
    check(withCase.size() > vertices.size());
    check(std::ranges::equal(std::as_bytes(std::span {vertices}),
                             std::as_bytes(std::span {withCase}.subspan(
                                 0, (std::size_t) vertices.size()))));
};

auto tSign = test("KeptBuildings/showTheirSigns") = []
{
    auto screens = build(keptTower).screens;
    auto base = World::Terrain::embedded().heightAt(towerMiddle);

    check(screens.vertices.size() == 4);
    check(screens.indices.size() == 6);
    check(std::abs(screens.bounds.minimum.x - (towerMiddle.x - 6.f)) < 0.001f);
    check(std::abs(screens.bounds.maximum.x - (towerMiddle.x + 6.f)) < 0.001f);
    check(std::abs(screens.bounds.minimum.y - (base + 16.f)) < 0.001f);
    check(std::abs(screens.bounds.maximum.y - (base + 24.f)) < 0.001f);
    check(std::abs(screens.bounds.minimum.z - (towerMiddle.z + 10.4f)) < 0.001f);

    for (auto& vertex: screens.vertices)
    {
        check(vertex.firstColourAndPattern.values[0] == 10);
        check(vertex.firstColourAndPattern.values[3]
              == (int) Render::ScreenPattern::Blocks);
        check(vertex.secondColourAndSeed.values[0] == 240);
        check(vertex.thirdColour.values[2] == 200);
    }

    check(build(noLandmark).screens.vertices.empty());
};

auto tReplaced = test("KeptBuildings/withoutTheFlagTheSolidsReplaceTheWalls") = []
{
    auto replaced = build(replacedTower);
    check(replaced.walls.vertices.empty());
    check(replaced.screens.vertices.size() == 4);
};

auto tSolid = test("KeptBuildings/areAsSolidAsBefore") = []
{
    auto tile = tileWithTower();
    Landmarks::openStreetLevel(tile.buildings, keptTower);

    check(tile.buildings.size() == 1);
    check(tile.buildings[0].outline == tileWithTower().buildings[0].outline);

    auto tiles = eacp::Vector<World::Tile> {tile};
    auto footprints = Movement::Footprints {{tiles.data(), tiles.size()}};
    auto [x, z] = towerMiddle;
    check(footprints.contains(towerMiddle));
    check(footprints.contains({x + 9.9f, z - 9.9f}));
    check(!footprints.contains({x, z + 10.4f}));
};

auto tTiers = test("KeptBuildings/haveNoTiers") = []
{
    for (auto& landmark: Landmarks::allLandmarks())
        if (landmark.keepsBuilding)
        {
            check(landmark.tiers.empty());
            check(!landmark.replacesBuilding());
        }
};
} // namespace KeptBuildingsTests
