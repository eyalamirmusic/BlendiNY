#pragma once

#include "CityCovers.h"
#include "LaneGuides.h"
#include "SportsGrounds.h"

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Render/RoadPaintMesh.h>
#include <blendiny/Render/Rod.h>
#include <blendiny/Render/RoofDetailRenderer.h>
#include <blendiny/Render/ScreenMesh.h>
#include <blendiny/Render/WallMesh.h>
#include <blendiny/Shapes/BuildingLook.h>
#include <blendiny/Shapes/SohoSlabs.h>
#include <blendiny/Shapes/TreeShapes.h>
#include <blendiny/Shapes/WallRecords.h>
#include <blendiny/World/RoofColours.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>
#include <blendiny/World/WaterTankSurvey.h>

#include <functional>

namespace blendiny::City
{
// All colours are sRGB.
Render::Color groundColourOf(World::Surface surface);

// `level` counts a building's roofs from 0, the main one. It only varies the
// colour of buildings missing from the survey.
Render::Color roofColourOf(int bin, int level, const World::RoofColours& survey);

struct SohoBuilding
{
    World::Building building;

    // From Shapes::sohoEdgeFrontagesOf().
    eacp::Vector<Shapes::Frontage> edgeFrontages;
};

// A tile with the ground and buildings that SoHo's own data adds to it.
struct CityTile
{
    World::Tile archived;
    eacp::Vector<World::GroundLayer> sohoGround;

    // Those with their middle in the tile.
    eacp::Vector<Shapes::SohoSlab> sohoSlabs;
    eacp::Vector<SohoBuilding> sohoBuildings;
};

struct BuildingColours
{
    static BuildingColours embedded();

    Shapes::StyleTable styles;
    World::RoofColours roofs;
    World::WaterTankSurvey waterTanks;
};

// Buildings can reach outside the tile.
struct TileMeshes
{
    // Landmarks' solids too, but no ponds.
    Render::Mesh groundAndRoofs;

    // The archived buildings come first, then SoHo's. A landmark with tiers has a
    // building record for each.
    Render::WallMesh walls;

    // Standing on the tile's ground, SoHo's included. For treeTileOf().
    eacp::Vector<Shapes::TreeInstance> trees;

    // Parapets and water tanks. Landmarks have none, unless they keep their building.
    Render::RoofDetails roofDetails;

    // For WaterRenderer::addPond(). Grass goes on 38 mm under them.
    Render::Mesh ponds;

    // The bright faces of landmarks' signs.
    Render::ScreenMesh screens;
};

TileMeshes
    meshesOf(CityTile tile,
             const World::Terrain& terrain,
             const BuildingColours& colours,
             Landmarks::LandmarkFinder landmarkWith = Landmarks::findLandmark);

// Flat, and just above the sea.
Render::Mesh coastalLandOf(const eacp::Vector<World::Ring>& shoreline);

// One rectangle that passes under the land and ends far beyond it.
Render::Mesh seaAround(const eacp::Vector<World::Ring>& shoreline);

struct BuiltTile
{
    World::TileKey key;
    TileMeshes meshes;
    Render::RoadPaintMesh roadPaint;
    SportsGrounds sportsGrounds;

    // Without those of SoHo's cobbled core.
    eacp::Vector<LaneGuide> laneGuides;

    // From cityCoversOf().
    eacp::Vector<Render::CutCell> covers;
};

// One mesh per piece of the bridge, in the same order.
eacp::Vector<Render::Mesh> bridgeMeshesOf(const Bridges::Bridge& bridge);

using TakeTile = std::function<void(BuiltTile tile)>;

struct CityMeshes
{
    // Builds on the shared thread pool and blocks until done.
    static CityMeshes embedded();

    // Needs less memory: hands over each tile on the calling thread, in ascending
    // order of key, and keeps none in `tiles`.
    static CityMeshes embedded(const TakeTile& takeTile);

    // One per tile, in ascending order of key.
    eacp::Vector<BuiltTile> tiles;

    Render::Mesh coastalLand;
    Render::Mesh sea;

    // The ground across the rivers, then its buildings.
    eacp::Vector<Render::Mesh> farLand;

    // The meshes of each bridge.
    eacp::Vector<eacp::Vector<Render::Mesh>> bridges;

    // Everything thin, in groups for RodRenderer::add(): one for each piece of each
    // bridge, then one for each landmark with thin bars.
    eacp::Vector<eacp::Vector<Render::Rod>> rods;
};
} // namespace blendiny::City
