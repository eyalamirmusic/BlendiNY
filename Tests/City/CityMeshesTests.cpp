#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/Rods.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Render/GroundCover.h>
#include <blendiny/Shapes/BuildingMesh.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/KerbStrips.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>

namespace CityMeshesTests
{
using namespace nano;
using namespace blendiny;
using Render::Bounds;
using Render::BuildingRecord;
using Render::Color;
using Render::Mesh;
using Render::MeshVertex;
using Render::ParapetInstance;
using Render::RoofDetails;
using Render::unpackedNormal;
using Render::Vec3;
using Render::WallMesh;
using Render::WallRecord;
using Render::WallVertex;
using Shapes::Frontage;

constexpr auto surveyedBin = 1000003;
constexpr auto unsurveyedBin = 9;

// A vertex, whatever covers it, or a building.
template <typename Coloured>
bool hasColour(const Coloured& vertex, const Color& colour)
{
    auto packed = eacp::GPU::UNorm8x4::fromFloats(colour.r, colour.g, colour.b, 1.f);
    return std::equal(vertex.colour.values, vertex.colour.values + 3, packed.values);
}

int countWithCover(const Mesh& mesh, Render::GroundCover cover)
{
    return (int) std::ranges::count_if(
        mesh.vertices,
        [&](const MeshVertex& vertex)
        { return vertex.colour.values[3] == (int) cover; });
}

int countWithColour(const Mesh& mesh, const Color& colour)
{
    return (int) std::ranges::count_if(mesh.vertices,
                                       [&](const MeshVertex& vertex)
                                       { return hasColour(vertex, colour); });
}

bool isSameVertex(const MeshVertex& a, const MeshVertex& b)
{
    return a.position == b.position
           && std::ranges::equal(a.normal.values, b.normal.values)
           && std::ranges::equal(a.colour.values, b.colour.values);
}

bool isSameMesh(const Mesh& a, const Mesh& b)
{
    return std::ranges::equal(a.vertices, b.vertices, isSameVertex)
           && std::ranges::equal(a.indices, b.indices) && a.bounds == b.bounds;
}

bool isSameParapet(const ParapetInstance& a, const ParapetInstance& b)
{
    return a.from == b.from && a.to == b.to && a.roofHeight == b.roofHeight
           && std::ranges::equal(a.colourAndHeight.values, b.colourAndHeight.values);
}

bool areSameRoofDetails(const RoofDetails& a, const RoofDetails& b)
{
    return std::ranges::equal(a.joinedParapets, b.joinedParapets, isSameParapet)
           && std::ranges::equal(a.openParapets, b.openParapets, isSameParapet)
           && isSameMesh(a.waterTanks, b.waterTanks);
}

bool isSameWallVertex(const WallVertex& a, const WallVertex& b)
{
    return a.position == b.position && a.along == b.along
           && std::ranges::equal(a.normal.values, b.normal.values)
           && a.wall == b.wall;
}

bool isSameWall(const WallRecord& a, const WallRecord& b)
{
    return a.building == b.building && a.width == b.width && a.floorY == b.floorY
           && a.rise == b.rise && a.firstStorey == b.firstStorey
           && a.floors == b.floors && a.frontage == b.frontage
           && a.startColumn == b.startColumn && a.startFloor == b.startFloor
           && a.elevation == b.elevation;
}

bool isSameBuilding(const BuildingRecord& a, const BuildingRecord& b)
{
    return a.seed == b.seed && a.type == b.type && a.tint == b.tint
           && a.finish == b.finish && a.strips == b.strips
           && a.exposure == b.exposure
           && std::ranges::equal(a.colour.values, b.colour.values);
}

bool areSameWalls(const WallMesh& a, const WallMesh& b)
{
    return std::ranges::equal(a.vertices, b.vertices, isSameWallVertex)
           && std::ranges::equal(a.indices, b.indices)
           && std::ranges::equal(a.walls, b.walls, isSameWall)
           && std::ranges::equal(a.buildings, b.buildings, isSameBuilding)
           && a.bounds == b.bounds;
}

template <typename AnyMesh>
Bounds extentsOf(const AnyMesh& mesh)
{
    auto bounds = Bounds {};

    for (auto& vertex: mesh.vertices)
        bounds.include(vertex.position);

    return bounds;
}

template <typename AnyMesh>
bool hasValidIndices(const AnyMesh& mesh)
{
    auto numVertices = (std::uint32_t) mesh.vertices.size();

    return mesh.indices.size() % 3 == 0
           && std::ranges::all_of(mesh.indices,
                                  [&](std::uint32_t index)
                                  { return index < numVertices; });
}

bool hasValidRecords(const WallMesh& mesh)
{
    auto numWalls = (std::uint32_t) mesh.walls.size();
    auto numBuildings = (std::uint32_t) mesh.buildings.size();

    return std::ranges::all_of(mesh.vertices,
                               [&](const WallVertex& vertex)
                               { return vertex.wall < numWalls; })
           && std::ranges::all_of(mesh.walls,
                                  [&](const WallRecord& wall)
                                  { return wall.building < numBuildings; });
}

template <typename AnyMesh>
int countTrianglesFacingAwayFromTheirNormals(const AnyMesh& mesh)
{
    auto count = 0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index) -> const auto&
        { return mesh.vertices[(int) mesh.indices[first + index]]; };

        auto a = corner(0).position;
        auto facing = cross(corner(1).position - a, corner(2).position - a);

        if (dot(facing, unpackedNormal(corner(0).normal)) <= 0.f)
            ++count;
    }

    return count;
}

World::Building makeTower(int bin, float x)
{
    auto building = World::Building {};
    building.bin = bin;
    building.type = 1;
    building.height = 30.f;
    building.groundStoreyHeight = 4.f;
    building.floors = 8;
    building.outline = {{x, 20.f}, {x + 20.f, 20.f}, {x + 20.f, 40.f}, {x, 40.f}};
    building.edgeStreets = {-1, -1, -1, -1};
    return building;
}

// A square from (10, 10) to (100, 100) with a kerb along x = 100.
World::GroundLayer makeSquare(World::Surface surface)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = {{10.f, 10.f}, {10.f, 100.f}, {100.f, 100.f}, {100.f, 10.f}};
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};
    layer.skirtIndices = {3, 2};
    return layer;
}

// Along the square's kerb.
World::GroundLayer makeRoad()
{
    auto road = makeSquare(World::Surface::Asphalt);
    road.points = {{100.f, 10.f}, {100.f, 100.f}, {120.f, 100.f}, {120.f, 10.f}};
    road.skirtIndices.clear();
    return road;
}

City::CityTile makeTile()
{
    auto tile = City::CityTile {};
    tile.archived.ground.add(makeSquare(World::Surface::Flags));
    tile.archived.buildings.add(makeTower(surveyedBin, 20.f));
    return tile;
}

City::TileMeshes build(const City::CityTile& tile)
{
    return City::meshesOf(
        tile, World::Terrain::embedded(), City::BuildingColours::embedded());
}

auto tGroundColours = test("CityMeshes/groundColourFollowsTheSurface") = []
{
    using World::Surface;

    auto mesh = build(makeTile()).groundAndRoofs;
    check(countWithColour(mesh, Color::fromRGB(0x807c78)) > 0);
    check(countWithColour(mesh, Color::fromRGB(0x737170)) > 0);
    check(countWithColour(mesh, Color::fromRGB(0x575655)) == 0);

    check(City::groundColourOf(Surface::Asphalt).toARGB() == 0xff575655);
    check(City::groundColourOf(Surface::Park).toARGB() == 0xff536b37);
    check(City::groundColourOf(Surface::Curb).toARGB() == 0xff737170);
};

auto tCovers = test("CityMeshes/groundTellsTheShaderWhatCoversIt") = []
{
    using Render::GroundCover;

    auto tile = makeTile();
    tile.archived.ground.add(makeRoad());
    auto mesh = build(tile).groundAndRoofs;

    check(countWithCover(mesh, GroundCover::Flags) > 0);
    check(countWithCover(mesh, GroundCover::Curb) > 0);
    check(countWithCover(mesh, GroundCover::None) == 4);
    check(countWithCover(mesh, GroundCover::KerbTopAlongZ) > 0);
    check(countWithCover(mesh, GroundCover::KerbTopAlongX) == 0);

    auto numAtKerb = countWithCover(mesh, GroundCover::GutterAtKerb);
    check(numAtKerb > 0);
    check(countWithCover(mesh, GroundCover::GutterAtFarSide) == numAtKerb);
};

auto tRoofColours = test("CityMeshes/roofColourIsTheSurveyedOne") = []
{
    auto survey = World::RoofColours::embedded();
    auto surveyed = Color::fromRGBA8(168, 159, 148).toARGB();

    check(City::roofColourOf(surveyedBin, 0, survey).toARGB() == surveyed);
    check(City::roofColourOf(surveyedBin, 3, survey).toARGB() == surveyed);
};

auto tFallbackRoofs = test("CityMeshes/unsurveyedRoofsVaryByBuildingAndLevel") = []
{
    auto survey = World::RoofColours::embedded();
    check(!survey.find(unsurveyedBin));

    check(City::roofColourOf(unsurveyedBin, 0, survey).toARGB() == 0xff898988);
    check(City::roofColourOf(unsurveyedBin, 1, survey).toARGB() == 0xff7a736a);
    check(City::roofColourOf(unsurveyedBin, 7, survey).toARGB() == 0xff686762);
};

auto tBuildingColours = test("CityMeshes/eachBuildingKeepsItsOwnColours") = []
{
    constexpr auto brick = 0;
    constexpr auto greyMetal = 31;

    auto tile = City::CityTile {};
    tile.archived.buildings.add(makeTower(surveyedBin, 20.f));
    tile.archived.buildings.add(makeTower(unsurveyedBin, 60.f));

    // Type 9 ignores the style table.
    tile.archived.buildings[0].type = 9;
    tile.archived.buildings[0].paletteVariant = brick;
    tile.archived.buildings[1].type = 9;
    tile.archived.buildings[1].paletteVariant = greyMetal;

    auto [roofs, walls, trees, details, ponds, screens] = build(tile);
    check(roofs.vertices.size() == 2 * 4);
    check(walls.vertices.size() == 2 * 4 * 4);

    auto isFirst = [](auto& vertex) { return vertex.position.x < 50.f; };

    for (auto& vertex: roofs.vertices)
        check(hasColour(vertex,
                        isFirst(vertex) ? Color::fromRGBA8(168, 159, 148)
                                        : Color::fromRGB(0x898988)));

    for (auto& vertex: walls.vertices)
    {
        auto& wall = walls.walls[(int) vertex.wall];
        auto& building = walls.buildings[(int) wall.building];
        check(hasColour(building,
                        Color::fromRGB(isFirst(vertex) ? 0x904e3c : 0x869298)));
    }
};

auto tWallRecords = test("CityMeshes/wallsCarryTheRecordsOfTheShapes") = []
{
    auto terrain = World::Terrain::embedded();
    auto colours = City::BuildingColours::embedded();

    auto tile = City::CityTile {};
    tile.archived.buildings.add(makeTower(surveyedBin, 20.f));
    tile.archived.buildings.add(makeTower(unsurveyedBin, 60.f));
    tile.archived.buildings[1].type = 7;
    tile.archived.buildings[1].paletteVariant = 5;
    tile.archived.buildings[1].edgeStreets = {3, -1, -2, -1};

    auto shapes = Shapes::BuildingMesh {};
    auto records = eacp::Vector<Shapes::WallRecord> {};
    auto walls = build(tile).walls;

    for (auto index = 0; index < 2; ++index)
    {
        auto& building = tile.archived.buildings[index];
        auto look = Shapes::lookOf(building, colours.styles);
        auto prisms = Shapes::prismsOf(building, terrain);
        auto frontages = Shapes::edgeFrontagesOf(building);

        Shapes::addBuilding(shapes, prisms, terrain);
        Shapes::addWallRecords(
            records,
            {building, prisms, frontages, look.type, (std::uint32_t) index},
            shapes,
            terrain);

        auto& record = walls.buildings[index];
        check(record.seed == (std::uint32_t) look.seed);
        check(record.type == look.type);
        check(record.tint == look.tint);
        check(record.finish == look.finish);
        check(record.exposure == (std::uint32_t) look.exception);
    }

    check(walls.buildings.size() == 2);
    check(walls.walls.size() == records.size());

    for (auto index = 0; index < records.size(); ++index)
    {
        auto& record = walls.walls[index];
        auto& expected = records[index];

        check(record.building == expected.building);
        check(record.width == expected.width);
        check(record.floorY == expected.floorY);
        check(record.rise == expected.rise);
        check(record.firstStorey == expected.firstStorey);
        check(record.floors == expected.floors);
        check(record.frontage == (std::uint8_t) expected.frontage);
        check(record.startColumn == expected.startColumn);
        check(record.startFloor == expected.startFloor);
        check(record.elevation == expected.elevation);
    }

    check(std::ranges::equal(walls.vertices,
                             shapes.wallVertices,
                             [](auto& a, auto& b)
                             { return a.along == b.along && a.wall == b.wall; }));
};

auto tMerge = test("CityMeshes/sohoIsAddedToTheArchivedTile") = []
{
    auto tile = makeTile();
    auto archived = build(tile);

    auto fronts = eacp::Vector<Frontage> {Frontage::street,
                                          Frontage::partyWall,
                                          Frontage::openSide,
                                          Frontage::partyWall};

    auto soho = City::CityTile {};
    soho.sohoGround.add(makeSquare(World::Surface::Asphalt));
    soho.sohoBuildings.add({makeTower(unsurveyedBin, 60.f), fronts});
    auto added = build(soho);
    check(!added.groundAndRoofs.vertices.empty());

    tile.sohoGround = soho.sohoGround;
    tile.sohoBuildings = soho.sohoBuildings;
    auto [mesh, walls, trees, details, ponds, screens] = build(tile);

    check(mesh.vertices.size()
          == archived.groundAndRoofs.vertices.size()
                 + added.groundAndRoofs.vertices.size());
    check(countWithColour(mesh, Color::fromRGB(0x807c78)) > 0);
    check(countWithColour(mesh, Color::fromRGB(0x575655)) > 0);
    check(hasValidIndices(mesh));

    check(hasValidIndices(walls));
    check(hasValidRecords(walls));
    check(walls.buildings.size() == 2);
    check(walls.walls.size() == 8);

    auto expectedFrontage = [](const WallVertex& vertex)
    {
        auto facing = unpackedNormal(vertex.normal).z;

        if (std::abs(facing) < 0.5f)
            return Frontage::partyWall;

        return facing < 0.f ? Frontage::street : Frontage::openSide;
    };

    for (auto& vertex: walls.vertices)
    {
        auto& wall = walls.walls[(int) vertex.wall];
        auto isSoho = vertex.position.x > 50.f;
        check(wall.building == (isSoho ? 1u : 0u));

        if (isSoho)
            check(wall.frontage == (std::uint8_t) expectedFrontage(vertex));
    }
};

auto tBounds = test("CityMeshes/boundsReachAsFarAsTheBuildings") = []
{
    auto tile = City::CityTile {};
    tile.archived.buildings.add(makeTower(surveyedBin, 150.f));

    auto [roofs, walls, trees, details, ponds, screens] = build(tile);
    check(roofs.bounds == extentsOf(roofs));
    check(walls.bounds == extentsOf(walls));

    for (auto& bounds: {roofs.bounds, walls.bounds})
    {
        check(bounds.minimum.x == 150.f);
        check(bounds.maximum.x == 170.f);
        check(bounds.maximum.x > (float) World::TileKey::sizeInMetres);
    }

    check(walls.bounds.size().y >= 30.f);
};

auto tRoofDetails = test("CityMeshes/roofDetailsStandOnTheRoofs") = []
{
    constexpr auto listedBin = 1000006;
    constexpr auto usualHeight = 137;

    for (auto bin: {unsurveyedBin, listedBin})
    {
        auto tile = City::CityTile {};
        tile.archived.buildings.add(makeTower(bin, 20.f));
        auto [roofs, walls, trees, details, ponds, screens] = build(tile);
        auto roofHeight = roofs.bounds.maximum.y;

        check(details.joinedParapets.size() == 4);
        check(details.openParapets.empty());
        check(details.waterTanks.indices.empty() == (bin != listedBin));

        for (auto& parapet: details.joinedParapets)
        {
            check(parapet.roofHeight == roofHeight);
            check(parapet.colourAndHeight.values[3] == usualHeight);
        }

        if (bin == listedBin)
            check(details.waterTanks.bounds.minimum.y == roofHeight);
    }
};

auto tOpenParapets = test("CityMeshes/parapetsWithAVisibleEndAreKeptApart") = []
{
    auto tile = City::CityTile {};
    auto tower = makeTower(unsurveyedBin, 20.f);
    tower.outline = {
        {20.f, 20.f}, {39.f, 20.f}, {40.f, 21.f}, {40.f, 40.f}, {20.f, 40.f}};
    tower.edgeStreets = {-1, -1, -1, -1, -1};
    tile.archived.buildings.add(tower);

    auto details = build(tile).roofDetails;
    check(details.joinedParapets.size() == 2);
    check(details.openParapets.size() == 2);
};

auto tWinding = test("CityMeshes/trianglesFaceTheirNormals") = []
{
    constexpr auto binWithTank = 1000006;
    auto tile = makeTile();
    tile.archived.buildings.add(makeTower(binWithTank, 60.f));
    auto [mesh, walls, trees, details, ponds, screens] = build(tile);

    check(mesh.indices.size() > 0);
    check(walls.indices.size() > 0);
    check(details.waterTanks.indices.size() > 0);
    check(countTrianglesFacingAwayFromTheirNormals(details.waterTanks) == 0);
    check(countTrianglesFacingAwayFromTheirNormals(mesh) == 0);
    check(countTrianglesFacingAwayFromTheirNormals(walls) == 0);
};

auto tIndices = test("CityMeshes/trianglesKeepTheOrderOfTheShapes") = []
{
    auto terrain = World::Terrain::embedded();
    auto tile = makeTile();
    tile.archived.ground.add(makeRoad());
    auto [mesh, walls, trees, details, ponds, screens] = build(tile);

    auto ground = Shapes::groundMeshOf(tile.archived, terrain);
    auto building = Shapes::BuildingMesh {};
    Shapes::addBuilding(
        building, Shapes::prismsOf(tile.archived.buildings[0], terrain), terrain);

    auto expected = eacp::Vector<std::uint32_t> {};
    auto firstVertex = std::uint32_t {0};

    auto addShape = [&](auto& indices, int numVertices)
    {
        for (auto index: indices)
            expected.add(firstVertex + index);

        firstVertex += (std::uint32_t) numVertices;
    };

    addShape(ground.indices, ground.vertices.size());
    addShape(building.roofIndices, building.roofVertices.size());

    auto strips = Shapes::kerbStripsOf(ground, tile.archived, terrain);
    check(!strips.indices.empty());
    addShape(strips.indices, strips.vertices.size());

    check(std::ranges::equal(mesh.indices, expected));
    check(std::ranges::equal(walls.indices, building.wallIndices));
};

auto tCoast = test("CityMeshes/coastalLandLiesJustAboveTheSea") = []
{
    auto shoreline = World::CityPlan::embedded().shoreline;
    check(shoreline.size() == 36);

    auto land = City::coastalLandOf(shoreline);
    auto sea = City::seaAround(shoreline);

    for (auto* mesh: {&land, &sea})
    {
        check(hasValidIndices(*mesh));
        check(mesh->bounds == extentsOf(*mesh));
    }

    check(land.bounds.minimum.y == -0.28f);
    check(land.bounds.maximum.y == -0.28f);
    check(sea.bounds.minimum.y == -0.42f);
    check(sea.bounds.maximum.y == -0.42f);
    check(countTrianglesFacingAwayFromTheirNormals(sea) == 0);

    constexpr auto horizon = 100'000.f;
    check(sea.bounds.minimum.x < land.bounds.minimum.x - horizon);
    check(sea.bounds.minimum.z < land.bounds.minimum.z - horizon);
    check(sea.bounds.maximum.x > land.bounds.maximum.x + horizon);
    check(sea.bounds.maximum.z > land.bounds.maximum.z + horizon);
};

double areaInside(const World::Ring& ring)
{
    auto doubled = 0.0;

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto& from = ring[index];
        auto& to = ring[(index + 1) % ring.size()];
        doubled += (double) from.x * to.z - (double) to.x * from.z;
    }

    return std::abs(doubled) * 0.5;
}

// Negative where triangles face down.
double areaFacingUp(const Mesh& mesh)
{
    auto doubled = 0.0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        auto a = corner(0);
        doubled += cross(corner(1) - a, corner(2) - a).y;
    }

    return doubled * 0.5;
}

auto tCoastArea = test("CityMeshes/coastalLandFillsEveryOutline") = []
{
    for (auto& outline: World::CityPlan::embedded().shoreline)
    {
        auto expected = areaInside(outline);
        auto area = areaFacingUp(City::coastalLandOf({outline}));

        check(expected > 0.0);
        check(std::abs(area / expected - 1.0) < 1e-3);
    }
};

using MeshesByKey = std::map<World::TileKey, const City::TileMeshes*>;

struct WallCorner
{
    Vec3 position;
    BuildingRecord building;
};

void addWallCorners(eacp::Vector<WallCorner>& corners, const WallMesh& mesh)
{
    for (auto& vertex: mesh.vertices)
    {
        auto& wall = mesh.walls[(int) vertex.wall];
        corners.add({vertex.position, mesh.buildings[(int) wall.building]});
    }
}

void checkSohoIsInside(const MeshesByKey& meshes, const World::Terrain& terrain)
{
    auto soho = World::Soho::embedded();
    auto archive = World::TileArchive::embedded();
    auto colours = City::BuildingColours::embedded();
    auto wallCorners = eacp::Vector<WallCorner> {};

    for (auto& ground: Shapes::sohoGround(soho))
    {
        auto withoutSoho =
            City::meshesOf({archive.load(ground.key), {}, {}}, terrain, colours);
        auto& merged = *meshes.at(ground.key);

        check(merged.groundAndRoofs.vertices.size()
              > withoutSoho.groundAndRoofs.vertices.size());
        addWallCorners(wallCorners, merged.walls);
    }

    auto numMissing = 0;

    for (auto& building: Shapes::sohoBuildings(soho, World::CityPlan::embedded()))
    {
        auto shape = Shapes::BuildingMesh {};
        Shapes::addBuilding(shape, Shapes::prismsOf(building, terrain), terrain);

        auto [x, y, z] = Vec3 {shape.wallVertices[0].x,
                               shape.wallVertices[0].y,
                               shape.wallVertices[0].z};
        auto [red, green, blue] = Shapes::wallColourOf(Shapes::sohoLookOf(building));
        auto colour = Color::fromRGBA8(red, green, blue);

        auto isItsCorner = [&](const WallCorner& corner)
        {
            return corner.position == Vec3 {x, y, z}
                   && hasColour(corner.building, colour);
        };

        numMissing += std::ranges::none_of(wallCorners, isItsCorner);
    }

    check(numMissing == 0);
}

auto tCity = test("CityMeshes/theWholeCityAssembles") = []
{
    constexpr auto comparedEvery = 100;

    auto city = City::CityMeshes::embedded();
    auto archive = World::TileArchive::embedded();
    auto terrain = World::Terrain::embedded();
    auto colours = City::BuildingColours::embedded();
    auto keys = archive.keys();
    auto meshes = MeshesByKey {};
    auto sohoKeys = eacp::Vector<World::TileKey> {};

    for (auto& ground: Shapes::sohoGround(World::Soho::embedded()))
        sohoKeys.add(ground.key);

    check(keys.size() == 2959);
    check(city.tiles.size() == keys.size());

    auto numInvalid = 0;
    auto numWithWrongBounds = 0;
    auto numReachingOutside = 0;
    auto numDifferent = 0;
    auto numWithMetal = 0;

    for (auto index = 0; index < city.tiles.size(); ++index)
    {
        auto& [key, tile, roadPaint, sportsGrounds] = city.tiles[index];
        auto& [mesh, walls, trees, details, ponds, screens] = tile;
        auto origin = key.origin();
        meshes[key] = &tile;

        check(key == keys[index]);
        numInvalid += !hasValidIndices(mesh) || !hasValidIndices(walls)
                      || !hasValidRecords(walls)
                      || !hasValidIndices(details.waterTanks);
        numWithWrongBounds +=
            mesh.bounds != extentsOf(mesh) || walls.bounds != extentsOf(walls)
            || details.waterTanks.bounds != extentsOf(details.waterTanks);
        numReachingOutside += walls.bounds.minimum.x < origin.x - 1.f
                              || walls.bounds.minimum.z < origin.z - 1.f;
        numWithMetal += countWithCover(mesh, Render::GroundCover::Metal) > 0;

        if (index % comparedEvery == 0 && !sohoKeys.contains(key))
        {
            auto alone =
                City::meshesOf({archive.load(key), {}, {}}, terrain, colours);
            numDifferent += !isSameMesh(mesh, alone.groundAndRoofs)
                            || !areSameWalls(walls, alone.walls)
                            || !areSameRoofDetails(details, alone.roofDetails);
        }
    }

    check(numInvalid == 0);
    check(numWithWrongBounds == 0);
    check(numReachingOutside > 0);
    check(numDifferent == 0);
    check(numWithMetal > 0 && numWithMetal < 10);
    check(!city.coastalLand.indices.empty());
    check(!city.sea.indices.empty());
    check(city.farLand.size() > 1);

    checkSohoIsInside(meshes, terrain);

    for (auto& landmark: Landmarks::allLandmarks())
    {
        if (landmark.thinBars.empty())
            continue;

        auto expected = City::rodsOf(landmark, terrain);
        auto isItsGroup = [&](const eacp::Vector<Render::Rod>& group)
        {
            return group.size() == expected.size()
                   && length(group.front().from - expected.front().from) < 0.001f;
        };

        check(std::ranges::count_if(city.rods, isItsGroup) == 1);
    }
};

auto tLandmarkRods = test("CityMeshes/rodsOfALandmarkStandAroundItsSolidsAxis") = []
{
    auto terrain = World::Terrain::embedded();
    auto landmark = Landmarks::Landmark {.frame = {{40.f, -70.f}, 0.4f},
                                         .solidsAxis = {3.f, 2.f}};
    landmark.thinBars = {{.from = {0.f, 5.f, 0.f}, .to = {0.f, 9.f, 1.f}}};

    auto rods = City::rodsOf(landmark, terrain);
    auto base = terrain.heightAt(landmark.frame.centre);
    auto start = landmark.frame.toWorld({3.f, 2.f});
    auto end = landmark.frame.toWorld({3.f, 3.f});

    check(rods.size() == 1);
    check(length(rods[0].from - Vec3 {start.x, base + 5.f, start.z}) < 0.001f);
    check(length(rods[0].to - Vec3 {end.x, base + 9.f, end.z}) < 0.001f);
};
} // namespace CityMeshesTests
