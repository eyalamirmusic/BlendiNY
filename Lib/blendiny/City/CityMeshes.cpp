#include "CityMeshes.h"

#include "FarLandMeshes.h"
#include "Ponds.h"
#include "RoadPaint.h"
#include "Rods.h"
#include "StonePiers.h"

#include <blendiny/Bridges/Bridges.h>
#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Render/GroundCover.h>
#include <blendiny/Render/SohoStone.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/KerbStrips.h>
#include <blendiny/Shapes/RoofDetails.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/Shapes/Triangulate.h>
#include <blendiny/Shapes/TunnelRoads.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/SohoMarkings.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Threads/ThreadPool.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <map>
#include <stdexcept>
#include <utility>

namespace blendiny::City
{
namespace
{
using Render::Bounds;
using Render::Color;
using Render::Mesh;
using Render::Vec3;

constexpr auto groundColours = std::array {0x575655u,
                                           0x807c78u,
                                           0x63615eu,
                                           0x536b37u,
                                           0x957b5du,
                                           0x67645bu,
                                           0x405e60u,
                                           0x566665u,
                                           0x345e3fu,
                                           0xbea883u,
                                           0x665d59u,
                                           0x737170u};

constexpr auto cobbleColour = 0x696560u;

constexpr auto unsurveyedRoofColours = std::array {0x686762u,
                                                   0x898988u,
                                                   0x7a736au,
                                                   0x9b9b96u,
                                                   0x5a5960u,
                                                   0xc4c2b9u,
                                                   0x958b81u,
                                                   0x8a8887u};

constexpr auto coastalLandColour = 0x63615eu;
constexpr auto coastalLandHeight = -0.28f;

constexpr auto seaColour = 0x2f4a55u;
constexpr auto seaHeight = -0.42f;
constexpr auto seaReach = 200'000.f;

constexpr auto up = Vec3 {0.f, 1.f, 0.f};

constexpr auto tilesPerBatch = 128;

Render::BuildingRecord recordOf(const Shapes::BuildingLook& look,
                                Shapes::SrgbColour wallColour)
{
    auto [red, green, blue] = wallColour;

    auto record = Render::BuildingRecord {};
    record.seed = (std::uint32_t) look.seed;
    record.type = (std::uint8_t) look.type;
    record.tint = (std::uint8_t) look.tint;
    record.finish = (std::uint8_t) look.finish;
    record.strips = (Render::StripStyle) look.strips;
    record.exposure = (std::uint32_t) look.exception;
    record.colour = {{red, green, blue, 0xff}};

    return record;
}

Render::WallRecord recordOf(const Shapes::WallRecord& wall)
{
    return {.building = wall.building,
            .width = wall.width,
            .floorY = wall.floorY,
            .rise = wall.rise,
            .firstStorey = wall.firstStorey,
            .floors = wall.floors,
            .frontage = (std::uint8_t) wall.frontage,
            .startColumn = wall.startColumn,
            .startFloor = wall.startFloor,
            .elevation = wall.elevation};
}

Render::ParapetInstance instanceOf(const Shapes::RoofParapet& parapet)
{
    using Shapes::ParapetSize;
    static_assert(ParapetSize::innerFace - ParapetSize::outerFace
                  == Render::parapetThickness);

    auto& [from, to, innerFrom, innerTo, isFromJoined, isToJoined] = parapet.shape;
    auto [red, green, blue] = parapet.colour;
    auto height = (std::uint8_t) std::lround(parapet.height * 255.f);

    return {.from = {from.x, from.z},
            .to = {to.x, to.z},
            .roofHeight = parapet.roofHeight,
            .colourAndHeight = {{red, green, blue, height}}};
}

void appendIndices(Mesh& mesh,
                   std::uint32_t firstVertex,
                   const eacp::Vector<std::uint32_t>& indices)
{
    for (auto index: indices)
        mesh.indices.add(firstVertex + index);
}

void append(Mesh& mesh, const Shapes::RoofDetailMesh& details)
{
    auto firstVertex = (std::uint32_t) mesh.vertices.size();

    for (auto& [position, normal, colour, isMetal]: details.vertices)
        mesh.addVertex(
            position,
            normal,
            Render::covered(Color::fromRGBA8(colour.red, colour.green, colour.blue),
                            isMetal ? Render::GroundCover::Metal
                                    : Render::GroundCover::None));

    appendIndices(mesh, firstVertex, details.indices);
}

Render::ScreenMesh screenMeshOf(const eacp::Vector<Shapes::ScreenPanel>& panels)
{
    static_assert((int) Shapes::ScreenPattern::blocks
                      == (int) Render::ScreenPattern::Blocks
                  && (int) Shapes::ScreenPattern::stripes
                         == (int) Render::ScreenPattern::Stripes
                  && (int) Shapes::ScreenPattern::ticker
                         == (int) Render::ScreenPattern::Ticker);

    auto mesh = Render::ScreenMesh {};

    for (auto& [picture, width, height, foot]: panels)
    {
        auto [x, y, z] = foot.front();
        auto look = Render::ScreenLook {
            .pattern = (Render::ScreenPattern) picture.pattern,
            .seed = (std::uint8_t) std::lround(x * 7.f + y * 5.f + z * 13.f)};

        for (auto index = std::size_t {0}; index < look.colours.size(); ++index)
        {
            auto [red, green, blue] = picture.colours[index];
            look.colours[index] = Color::fromRGBA8(red, green, blue);
        }

        mesh.addPanel(look, {width, height}, std::span {foot});
    }

    return mesh;
}

struct TileBuildings
{
    TileBuildings(const World::Terrain& terrainToUse,
                  const World::RoofColours& surveyToUse,
                  const World::WaterTankSurvey& tankSurveyToUse,
                  Landmarks::LandmarkFinder landmarkFinder)
        : terrain(terrainToUse)
        , survey(surveyToUse)
        , tankSurvey(tankSurveyToUse)
        , landmarkWith(landmarkFinder)
    {
    }

    void add(const World::Building& building,
             const Shapes::BuildingLook& look,
             const eacp::Vector<Shapes::Frontage>& edgeFrontages)
    {
        auto* landmark = landmarkWith(building.bin);
        auto isFirst = landmark && building.bin == landmark->bins.front();
        auto isKept = landmark && landmark->keepsBuilding;

        if (landmark && landmark->replacesBuilding())
        {
            if (isFirst)
                addTiers(*landmark, look);

            return;
        }

        if (isKept && isFirst)
            Landmarks::addSolids(landmarkSolids, *landmark, terrain);

        auto prisms = Shapes::prismsOf(building, terrain);
        auto source =
            Shapes::WallSource {.building = building,
                                .prisms = prisms,
                                .edgeFrontages = edgeFrontages,
                                .type = look.type,
                                .buildingIndex = (std::uint32_t) buildings.size()};

        Shapes::addBuilding(shapes, prisms, terrain);
        Shapes::addWallRecords(walls, source, shapes, terrain);
        buildings.add(recordOf(look, Shapes::wallColourOf(look)));

        for (auto level = 0; roofColours.size() < (int) shapes.numParts; ++level)
            roofColours.add(roofColourOf(building.bin, level, survey));

        if (hasStonePiers(building.bin))
            addWallStone(prisms);

        if (!landmark || isKept)
            roofed.add({.bin = building.bin,
                        .height = building.height,
                        .type = look.type,
                        .yearBuilt = building.yearBuilt,
                        .numListedTanks = tankSurvey.tanksOn(building.bin),
                        .prisms = std::move(prisms)});
    }

    // Of the building that was added last.
    void addWallStone(const eacp::Vector<Shapes::Prism>& prisms)
    {
        auto isOfAnother = [&](const Shapes::WallRecord& wall)
        { return (int) wall.building != buildings.size() - 1; };

        auto first = std::ranges::find_if_not(walls, isOfAnother) - walls.begin();
        auto stone = wallStoneOf(
            {.walls = std::span {shapes.walls}.subspan((std::size_t) first),
             .corners =
                 std::span {shapes.wallVertices}.subspan((std::size_t) first * 4),
             .records = std::span {walls}.subspan((std::size_t) first),
             .prisms = prisms,
             .look = buildings.back()});

        for (auto& [axis, piers, courses]: stone)
        {
            Landmarks::addSolids(landmarkSolids, piers, axis);
            Landmarks::addSolids(landmarkSolids, courses, axis);
        }
    }

    void addTiers(const Landmarks::Landmark& landmark,
                  const Shapes::BuildingLook& replacedLook)
    {
        auto shape = Landmarks::LandmarkShape {landmark, terrain};
        shape.addTo(shapes, walls, (std::uint32_t) buildings.size());
        Landmarks::addSolids(landmarkSolids, landmark, terrain);

        for (auto [look, colour]: shape.looks)
        {
            if (look.seed == 0)
                look.seed = replacedLook.seed;

            buildings.add(recordOf(look, colour));
        }

        for (auto& tier: landmark.tiers)
        {
            auto [red, green, blue] = tier.roofColour;
            roofColours.add(Color::fromRGBA8(red, green, blue));
        }
    }

    Render::RoofDetails roofDetails() const
    {
        auto shaped = Shapes::roofDetailsOf(roofed);
        auto details = Render::RoofDetails {};

        for (auto& parapet: shaped.parapets)
        {
            auto isJoined = parapet.shape.isFromJoined && parapet.shape.isToJoined;
            auto& group = isJoined ? details.joinedParapets : details.openParapets;
            group.add(instanceOf(parapet));
        }

        details.waterTanks.vertices.reserve(shaped.waterTanks.vertices.size());
        details.waterTanks.indices.reserve(shaped.waterTanks.indices.size());
        append(details.waterTanks, shaped.waterTanks);
        return details;
    }

    Render::WallMesh wallMesh() const
    {
        auto mesh = Render::WallMesh {};
        mesh.vertices.reserve(shapes.wallVertices.size());
        mesh.walls.reserve(walls.size());

        for (auto& vertex: shapes.wallVertices)
        {
            auto position = Vec3 {vertex.x, vertex.y, vertex.z};
            auto normal = Vec3 {vertex.normalX, vertex.normalY, vertex.normalZ};

            mesh.vertices.add({position,
                               vertex.along,
                               Render::packedNormal(normal),
                               {vertex.wall}});
            mesh.bounds.include(position);
        }

        for (auto& wall: walls)
            mesh.walls.add(recordOf(wall));

        mesh.indices = shapes.wallIndices;
        mesh.buildings = buildings;

        return mesh;
    }

    const World::Terrain& terrain;
    const World::RoofColours& survey;
    const World::WaterTankSurvey& tankSurvey;
    Landmarks::LandmarkFinder landmarkWith;

    Shapes::BuildingMesh shapes;
    eacp::Vector<Shapes::RoofedBuilding> roofed;
    eacp::Vector<Shapes::WallRecord> walls;
    eacp::Vector<Render::BuildingRecord> buildings;

    // One per part of `shapes`.
    eacp::Vector<Color> roofColours;

    Shapes::RoofDetailMesh landmarkSolids;
};

template <typename Vertex, typename ColourOf>
void append(Mesh& mesh,
            const eacp::Vector<Vertex>& vertices,
            const eacp::Vector<std::uint32_t>& indices,
            const ColourOf& colourOf)
{
    auto firstVertex = (std::uint32_t) mesh.vertices.size();

    for (auto& vertex: vertices)
        mesh.addVertex({vertex.x, vertex.y, vertex.z},
                       {vertex.normalX, vertex.normalY, vertex.normalZ},
                       colourOf(vertex));

    appendIndices(mesh, firstVertex, indices);
}

Color kerbStripColourOf(const Shapes::KerbStripVertex& vertex)
{
    using Render::GroundCover;
    using Shapes::KerbStrip;
    static_assert(Shapes::gutterWidth == Render::gutterWidth);

    if (vertex.strip == KerbStrip::Gutter)
        return Render::gutterAt(groundColourOf(World::Surface::Asphalt),
                                vertex.metresFromKerb);

    auto cover = vertex.strip == KerbStrip::TopAlongX ? GroundCover::KerbTopAlongX
                                                      : GroundCover::KerbTopAlongZ;
    return Render::covered(groundColourOf(World::Surface::Flags), cover);
}

Render::GroundCover coverOf(Shapes::SlabStone stone)
{
    using Render::GroundCover;
    using Shapes::SlabStone;

    switch (stone)
    {
        case SlabStone::Granite:
            return GroundCover::SohoGranite;
        case SlabStone::Bluestone:
            return GroundCover::SohoBluestone;
        case SlabStone::Cement:
            return GroundCover::SohoCement;
        case SlabStone::Kerb:
            break;
    }

    return GroundCover::SohoKerbStone;
}

void appendKerbFaces(Mesh& mesh, const Shapes::SohoSlab& slab, float height)
{
    auto [west, north] = slab.northWest;
    auto [east, south] = slab.southEast;

    auto addFace = [&](const Vec3& topLeft, const Vec3& topRight)
    {
        Render::addSohoKerbFace(mesh,
                                {.topLeft = topLeft,
                                 .topRight = topRight,
                                 .height = Shapes::kerbDrop,
                                 .stone = coverOf(slab.stone),
                                 .tint = slab.tint});
    };

    if (slab.towardsRoad.x > 0.f)
        addFace({east, height, south}, {east, height, north});

    if (slab.towardsRoad.x < 0.f)
        addFace({west, height, north}, {west, height, south});

    if (slab.towardsRoad.z > 0.f)
        addFace({west, height, south}, {east, height, south});

    if (slab.towardsRoad.z < 0.f)
        addFace({east, height, north}, {west, height, north});
}

int numKerbFacesOf(const eacp::Vector<Shapes::SohoSlab>& slabs)
{
    auto count = 0;

    for (auto& slab: slabs)
        count += (slab.towardsRoad.x != 0.f) + (slab.towardsRoad.z != 0.f);

    return count;
}

void append(Mesh& mesh,
            const eacp::Vector<Shapes::SohoSlab>& slabs,
            const World::Terrain& terrain)
{
    auto level = Shapes::groundLevelOf((int) World::Surface::Flags);

    for (auto& slab: slabs)
    {
        auto height = terrain.heightAt(slab.middle()) + level;
        Render::addSohoSlab(
            mesh,
            {.northWest = {slab.northWest.x, height, slab.northWest.z},
             .southEast = {slab.southEast.x, height, slab.southEast.z},
             .stone = coverOf(slab.stone),
             .tint = slab.tint});
        appendKerbFaces(mesh, slab, height);
    }
}

World::TileKey tileAt(World::PointXZ point)
{
    auto tileIndexAt = [](float position)
    { return (int) std::floor(position / World::TileKey::sizeInMetres); };

    return {tileIndexAt(point.x), tileIndexAt(point.z)};
}

World::TileKey tileAroundMiddleOf(const World::Ring& outline)
{
    auto bounds = Bounds {};

    for (auto [x, z]: outline)
        bounds.include(Vec3 {x, 0.f, z});

    auto middle = bounds.centre();
    return tileAt({middle.x, middle.z});
}

using CityTiles = std::map<World::TileKey, CityTile>;

// CityTile::archived stays empty.
CityTiles tilesWithSoho(const World::TileArchive& archive,
                        const World::CityPlan& plan)
{
    auto soho = World::Soho::embedded();
    auto tiles = CityTiles {};

    for (auto key: archive.keys())
        tiles.try_emplace(key);

    for (auto& ground: Shapes::sohoGround(soho))
        tiles.at(ground.key).sohoGround = ground.ground;

    for (auto& slab: Shapes::sohoSlabs(soho))
        tiles.at(tileAt(slab.middle())).sohoSlabs.add(slab);

    for (auto& building: Shapes::sohoBuildings(soho, plan))
        tiles.at(tileAroundMiddleOf(building.outline))
            .sohoBuildings.add(
                {building, Shapes::sohoEdgeFrontagesOf(building, soho)});

    return tiles;
}

template <typename Work>
void forEachOnThreadPool(int count, const Work& work)
{
    auto errors = eacp::Vector<std::exception_ptr>(count);
    auto group = eacp::Threads::TaskGroup {};

    for (auto index = 0; index < count; ++index)
    {
        auto workOnOne = [&, index]
        {
            try
            {
                work(index);
            }
            catch (...)
            {
                errors[index] = std::current_exception();
            }
        };

        if (!group.submit(workOnOne))
            throw std::runtime_error("the thread pool is stopping");
    }

    group.wait();

    for (auto& error: errors)
        if (error)
            std::rethrow_exception(error);
}

void moveSohoGroundIntoArchived(CityTile& tile)
{
    for (auto& layer: tile.sohoGround)
        tile.archived.ground.add(std::move(layer));

    tile.sohoGround.clear();
}

using TilesByKey = std::map<World::TileKey, const World::Tile*>;

eacp::Vector<const World::Tile*> neighboursOf(World::TileKey key,
                                              const TilesByKey& tiles)
{
    auto neighbours = eacp::Vector<const World::Tile*> {};

    for (auto i = key.i - 1; i <= key.i + 1; ++i)
        for (auto j = key.j - 1; j <= key.j + 1; ++j)
        {
            auto found = tiles.find({i, j});

            if (found != tiles.end() && found->first != key)
                neighbours.add(found->second);
        }

    return neighbours;
}

void buildTiles(const World::CityPlan& plan, const TakeTile& takeTile)
{
    auto archive = World::TileArchive::embedded();
    auto terrain = World::Terrain::embedded();
    auto colours = BuildingColours::embedded();

    auto tiles = eacp::Vector<CityTile> {};
    auto built = eacp::Vector<BuiltTile> {};

    for (auto& [key, tile]: tilesWithSoho(archive, plan))
    {
        tiles.add(tile);
        built.add({key, {}, {}, {}, {}, {}});
    }

    const auto sohoMarkings = World::SohoMarkings {World::Soho::embedded()};

    auto loadOne = [&](int index)
    {
        auto& tile = tiles[index];
        tile.archived = archive.load(built[index].key);
        built[index].laneGuides = laneGuidesOf(tile.archived);
        sohoMarkings.addTo(tile.archived);
        moveSohoGroundIntoArchived(tile);
    };

    forEachOnThreadPool(built.size(), loadOne);

    auto tunnelRoads = Shapes::TunnelRoads {plan.shoreline};

    for (auto& tile: tiles)
        tunnelRoads.add(tile.archived);

    for (auto& tile: tiles)
        tunnelRoads.removeFrom(tile.archived);

    auto tilesByKey = TilesByKey {};

    for (auto& tile: tiles)
        tilesByKey[tile.archived.key] = &tile.archived;

    const auto cellCovers = Render::CellCovers {};

    auto paintOne = [&](int index)
    {
        auto& tile = tiles[index].archived;
        built[index].roadPaint = roadPaintOf(Shapes::roadMarkingMeshOf(
            tile, terrain, neighboursOf(tile.key, tilesByKey)));
        built[index].sportsGrounds = sportsGroundsOf(tile, terrain);
        built[index].covers = cityCoversOf(tile, cellCovers);
    };

    forEachOnThreadPool(built.size(), paintOne);

    for (auto first = 0; first < built.size(); first += tilesPerBatch)
    {
        auto count = std::min(tilesPerBatch, built.size() - first);

        auto buildOne = [&](int offset)
        {
            auto index = first + offset;
            built[index].meshes =
                meshesOf(std::move(tiles[index]), terrain, colours);
        };

        forEachOnThreadPool(count, buildOne);

        for (auto index = first; index < first + count; ++index)
            takeTile(std::move(built[index]));
    }
}

eacp::Vector<Mesh> embeddedFarLand()
{
    auto far = World::FarLand::embedded();
    auto meshes = eacp::Vector<Mesh> {farGroundOf(far)};

    for (auto& mesh: farBuildingsOf(far, World::Terrain::embedded()))
        meshes.add(std::move(mesh));

    return meshes;
}

eacp::Vector<eacp::Vector<Render::Rod>>
    allRodsOf(const eacp::Vector<Bridges::Bridge>& bridges,
              const World::Terrain& terrain)
{
    auto rods = eacp::Vector<eacp::Vector<Render::Rod>> {};

    for (auto& bridge: bridges)
        for (auto& piece: bridge.pieces)
            rods.add(rodsOf(piece.bars, bridge.frame));

    for (auto& landmark: Landmarks::allLandmarks())
        if (!landmark.thinBars.empty())
            rods.add(rodsOf(landmark, terrain));

    return rods;
}

eacp::Vector<eacp::Vector<Mesh>>
    allBridgeMeshesOf(const eacp::Vector<Bridges::Bridge>& bridges)
{
    auto meshes = eacp::Vector<eacp::Vector<Mesh>>(bridges.size());

    forEachOnThreadPool(bridges.size(),
                        [&](int index)
                        { meshes[index] = bridgeMeshesOf(bridges[index]); });
    return meshes;
}
} // namespace

eacp::Vector<Mesh> bridgeMeshesOf(const Bridges::Bridge& bridge)
{
    auto meshes = eacp::Vector<Mesh> {};

    for (auto& piece: bridge.pieces)
    {
        auto details = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(details, piece.solids, bridge.frame);
        append(meshes.create(), details);
    }

    return meshes;
}

Color groundColourOf(World::Surface surface)
{
    return Color::fromRGB(groundColours.at((std::size_t) surface));
}

Color roofColourOf(int bin, int level, const World::RoofColours& survey)
{
    if (auto seen = survey.find(bin))
        return Color::fromRGBA8(seen->red, seen->green, seen->blue);

    auto index = (std::size_t) (bin + level) % unsurveyedRoofColours.size();
    return Color::fromRGB(unsurveyedRoofColours[index]);
}

BuildingColours BuildingColours::embedded()
{
    return {Shapes::StyleTable::embedded(),
            World::RoofColours::embedded(),
            World::WaterTankSurvey::embedded()};
}

TileMeshes meshesOf(CityTile tile,
                    const World::Terrain& terrain,
                    const BuildingColours& colours,
                    Landmarks::LandmarkFinder landmarkWith)
{
    moveSohoGroundIntoArchived(tile);
    Landmarks::correctSizes(tile.archived.buildings);
    Landmarks::addPaving(tile.archived);

    auto ground = Shapes::groundMeshOf(tile.archived, terrain);
    auto strips = Shapes::kerbStripsOf(ground, tile.archived, terrain);
    auto buildings =
        TileBuildings {terrain, colours.roofs, colours.waterTanks, landmarkWith};

    for (auto& building: tile.archived.buildings)
        buildings.add(building,
                      Shapes::lookOf(building, colours.styles),
                      Shapes::edgeFrontagesOf(building));

    for (auto& [building, edgeFrontages]: tile.sohoBuildings)
        buildings.add(building, Shapes::sohoLookOf(building), edgeFrontages);

    auto& shapes = buildings.shapes;
    auto& solids = buildings.landmarkSolids;
    auto [dryGround, ponds] = separatePonds(std::move(ground));
    auto mesh = Mesh {};

    auto numSlabSides = tile.sohoSlabs.size() + numKerbFacesOf(tile.sohoSlabs);

    mesh.vertices.reserve(dryGround.vertices.size() + shapes.roofVertices.size()
                          + strips.vertices.size() + solids.vertices.size()
                          + numSlabSides * 4);
    mesh.indices.reserve(dryGround.indices.size() + shapes.roofIndices.size()
                         + strips.indices.size() + solids.indices.size()
                         + numSlabSides * 6);

    // Before the ground they hide, which is then never shaded.
    append(mesh, tile.sohoSlabs, terrain);

    append(mesh,
           dryGround.vertices,
           dryGround.indices,
           [](const Shapes::GroundVertex& vertex)
           {
               if (vertex.isCobbled)
                   return Render::covered(Color::fromRGB(cobbleColour),
                                          Render::GroundCover::Cobbles);

               if (vertex.isSohoStone)
                   return Render::covered(Color::fromRGB(Render::sohoStoneTint),
                                          Render::GroundCover::SohoStone);

               return Render::covered(
                   groundColourOf(World::surfaceFromCode(vertex.surface)),
                   (Render::GroundCover) vertex.surface);
           });

    append(mesh,
           shapes.roofVertices,
           shapes.roofIndices,
           [&](const Shapes::RoofVertex& vertex)
           { return buildings.roofColours[(int) vertex.part]; });

    append(mesh, strips.vertices, strips.indices, kerbStripColourOf);
    append(mesh, solids);

    return {std::move(mesh),
            buildings.wallMesh(),
            Shapes::treeInstancesOf(tile.archived, terrain),
            buildings.roofDetails(),
            std::move(ponds),
            screenMeshOf(solids.screens)};
}

Mesh coastalLandOf(const eacp::Vector<World::Ring>& shoreline)
{
    auto mesh = Mesh {};

    for (auto& outline: shoreline)
    {
        auto firstVertex = (std::uint32_t) mesh.vertices.size();

        for (auto [x, z]: outline)
            mesh.addVertex(
                {x, coastalLandHeight, z}, up, Color::fromRGB(coastalLandColour));

        appendIndices(mesh, firstVertex, Shapes::triangulate(outline, {}));
    }

    return mesh;
}

Mesh seaAround(const eacp::Vector<World::Ring>& shoreline)
{
    auto land = Bounds {};

    for (auto& outline: shoreline)
        for (auto [x, z]: outline)
            land.include(Vec3 {x, seaHeight, z});

    auto west = land.minimum.x - seaReach;
    auto east = land.maximum.x + seaReach;
    auto north = land.minimum.z - seaReach;
    auto south = land.maximum.z + seaReach;

    auto mesh = Mesh {};
    auto addCorner = [&](float x, float z)
    { return mesh.addVertex({x, seaHeight, z}, up, Color::fromRGB(seaColour)); };

    auto northWest = addCorner(west, north);
    auto southWest = addCorner(west, south);
    auto southEast = addCorner(east, south);
    auto northEast = addCorner(east, north);

    mesh.addTriangle(northWest, southWest, southEast);
    mesh.addTriangle(northWest, southEast, northEast);
    return mesh;
}

CityMeshes CityMeshes::embedded()
{
    auto tiles = eacp::Vector<BuiltTile> {};
    auto city = embedded([&](BuiltTile tile) { tiles.add(std::move(tile)); });
    city.tiles = std::move(tiles);
    return city;
}

CityMeshes CityMeshes::embedded(const TakeTile& takeTile)
{
    // First, so that the tiles reuse the memory it needs only while building.
    auto farLand = embeddedFarLand();
    auto plan = World::CityPlan::embedded();
    auto terrain = World::Terrain::embedded();
    auto bridges = Bridges::allBridges(terrain);

    buildTiles(plan, takeTile);

    return {{},
            coastalLandOf(plan.shoreline),
            seaAround(plan.shoreline),
            std::move(farLand),
            allBridgeMeshesOf(bridges),
            allRodsOf(bridges, terrain)};
}
} // namespace blendiny::City
