#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Movement/Footprints.h>
#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/Surroundings/CitySurroundings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace DrawnLandmarksTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

constexpr auto bryantCourt = 1090617;
constexpr auto empireState = 1015862;
constexpr auto flatiron = 1016278;
constexpr auto oneWorldTrade = 1088469;

constexpr auto flatironTile = World::TileKey {-2, -15};
constexpr auto bryantCourtTile = World::TileKey {-5, -24};
constexpr auto empireStateTile = World::TileKey {-3, -20};
constexpr auto oneWorldTradeTile = World::TileKey {-2, 8};

constexpr auto chrysler = 1036156;
constexpr auto chryslerTile = World::TileKey {0, -25};

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

City::TileMeshes build(const World::Tile& tile)
{
    static const auto colours = City::BuildingColours::embedded();
    return City::meshesOf({tile, {}, {}}, terrain(), colours);
}

// One tile of the city, with and without the landmark that stands in it.
struct Scene
{
    Scene(World::TileKey key, int bin)
        : tile(World::TileArchive::embedded().load(key))
    {
        auto isLandmark = [&](const World::Building& other)
        { return other.bin == bin; };

        check(std::ranges::count_if(tile.buildings, isLandmark) == 1);
        building = *std::ranges::find_if(tile.buildings, isLandmark);

        auto others = tile;
        others.buildings.eraseIf(isLandmark);
        withoutIt = build(others);
        whole = build(tile);

        auto bounds = Movement::PlanBounds::of(building.outline);
        base = terrain().heightAt({(bounds.lowest.x + bounds.highest.x) * 0.5f,
                                   (bounds.lowest.z + bounds.highest.z) * 0.5f});
    }

    World::Tile tile;
    World::Building building;
    City::TileMeshes whole;
    City::TileMeshes withoutIt;
    float base = 0.f;
};

// Those of the building at `index` of the mesh and of the later ones.
eacp::Vector<eacp::Maths::Vec3>
    wallCornersOf(const Render::WallMesh& mesh, int firstBuilding, int numBuildings)
{
    auto corners = eacp::Vector<eacp::Maths::Vec3> {};

    for (auto& vertex: mesh.vertices)
    {
        auto building = (int) mesh.walls[(int) vertex.wall].building;

        if (building >= firstBuilding && building < firstBuilding + numBuildings)
            corners.add(vertex.position);
    }

    return corners;
}

int indexOf(const World::Tile& tile, int bin)
{
    auto found = std::ranges::find(tile.buildings, bin, &World::Building::bin);
    return (int) (found - tile.buildings.begin());
}

float metresToRing(PointXZ point, const World::Ring& ring)
{
    auto nearest = std::numeric_limits<float>::max();

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto x = to.x - from.x;
        auto z = to.z - from.z;
        auto along = ((point.x - from.x) * x + (point.z - from.z) * z)
                     / std::max(x * x + z * z, 1e-6f);
        along = std::clamp(along, 0.f, 1.f);
        nearest = std::min(
            nearest,
            std::hypot(point.x - from.x - x * along, point.z - from.z - z * along));
    }

    return nearest;
}

// The highest triangle over the point.
float roofHeightAt(const Render::Mesh& mesh, PointXZ point)
{
    auto highest = std::numeric_limits<float>::lowest();

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index]].position; };

        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);

        auto side = [&](const auto& from, const auto& to)
        {
            return (to.x - from.x) * (point.z - from.z)
                   - (to.z - from.z) * (point.x - from.x);
        };

        auto [least, most] = std::minmax({side(a, b), side(b, c), side(c, a)});

        if (least >= 0.f || most <= 0.f)
            highest = std::max(highest, std::max({a.y, b.y, c.y}));
    }

    return highest;
}

template <typename Visitor>
void forEachPointInside(const World::Building& building, Visitor&& visit)
{
    constexpr auto spacing = 3.f;
    constexpr auto awayFromWalls = 1.6f;
    auto bounds = Movement::PlanBounds::of(building.outline);
    auto footprint = Movement::Footprint {building};

    for (auto x = bounds.lowest.x; x < bounds.highest.x; x += spacing)
        for (auto z = bounds.lowest.z; z < bounds.highest.z; z += spacing)
            if (footprint.contains({x, z})
                && metresToRing({x, z}, building.outline) > awayFromWalls)
                visit(PointXZ {x, z});
}

int numParapetsOf(const Render::RoofDetails& details)
{
    return details.joinedParapets.size() + details.openParapets.size();
}

void checkIsDrawnOnce(const Scene& scene, int numRecords)
{
    auto& whole = scene.whole.walls;
    auto& others = scene.withoutIt.walls;
    check(whole.buildings.size() == others.buildings.size() + numRecords);

    auto first = indexOf(scene.tile, scene.building.bin);
    auto corners = wallCornersOf(whole, first, numRecords);
    check(whole.vertices.size() == others.vertices.size() + corners.size());

    auto numInsideAnother = 0;

    for (auto& vertex: others.vertices)
    {
        auto point = PointXZ {vertex.position.x, vertex.position.z};
        numInsideAnother += Movement::isInside(scene.building.outline, point)
                            && metresToRing(point, scene.building.outline) > 1.f;
    }

    check(numInsideAnother == 0);
}

void checkHasNoRoofDetails(const Scene& scene)
{
    auto& details = scene.whole.roofDetails;
    auto& others = scene.withoutIt.roofDetails;

    check(numParapetsOf(details) == numParapetsOf(others));
    check(details.waterTanks.vertices.size() == others.waterTanks.vertices.size());
}

auto tLowTower = test("DrawnLandmarks/theTowerInBryantParkIsLow") = []
{
    auto scene = Scene {bryantCourtTile, bryantCourt};
    check(scene.building.height > 190.f);
    checkIsDrawnOnce(scene, 1);
    checkHasNoRoofDetails(scene);

    auto numPoints = 0;
    auto numWrong = 0;

    auto checkRoof = [&](PointXZ point)
    {
        auto roof = roofHeightAt(scene.whole.groundAndRoofs, point);
        ++numPoints;
        numWrong += std::abs(roof - scene.base - 25.91f) > 0.01f;
    };

    forEachPointInside(scene.building, checkRoof);
    check(numPoints > 50);
    check(numWrong == 0);
};

auto tEmpireOnce = test("DrawnLandmarks/theEmpireStateBuildingLeavesNoHole") = []
{
    auto scene = Scene {empireStateTile, empireState};
    auto& tiers = Landmarks::findLandmark(empireState)->tiers;
    checkIsDrawnOnce(scene, tiers.size());
    checkHasNoRoofDetails(scene);

    constexpr auto lowestRoof = 12.f;
    auto numPoints = 0;
    auto numHoles = 0;

    auto checkRoof = [&](PointXZ point)
    {
        auto roof = roofHeightAt(scene.whole.groundAndRoofs, point) - scene.base;
        ++numPoints;
        numHoles += roof < lowestRoof;
    };

    forEachPointInside(scene.building, checkRoof);
    check(numPoints > 500);
    check(numHoles == 0);
};

auto tEmpireTip = test("DrawnLandmarks/theEmpireStateBuildingEndsInItsAntenna") = []
{
    auto scene = Scene {empireStateTile, empireState};
    auto& drawn = scene.whole.groundAndRoofs;

    // Of the city's data, above sea level.
    check(std::abs(drawn.bounds.maximum.y - 458.4f) < 0.1f);

    auto axis = Landmarks::findLandmark(empireState)->frame.toWorld({10.31f, 1.42f});
    check(std::abs(roofHeightAt(drawn, axis) - drawn.bounds.maximum.y) < 0.01f);
};

auto tSpireCores = test("DrawnLandmarks/thinBarsReachTheTipsOfTheSpires") = []
{
    struct Spire
    {
        int bin;
        float foot;
        float tip;
    };

    for (auto [bin, foot, tip]:
         {Spire {empireState, 393.1f, 443.179f}, Spire {chrysler, 294.4f, 318.9f}})
    {
        auto reached = foot;

        for (auto& bar: Landmarks::findLandmark(bin)->thinBars)
        {
            auto isOnTheAxis = bar.from.x == 0.f && bar.from.z == 0.f;

            if (isOnTheAxis)
            {
                check(bar.from.y == reached);
                check(bar.thickness > 0.f);
                reached = bar.to.y;
            }
        }

        check(reached == tip);
    }
};

auto tColours = test("DrawnLandmarks/tiersKeepTheirColours") = []
{
    auto scene = Scene {empireStateTile, empireState};
    auto first = indexOf(scene.tile, empireState);
    auto& tiers = Landmarks::findLandmark(empireState)->tiers;

    for (auto index = 0; index < tiers.size(); ++index)
    {
        auto& record = scene.whole.walls.buildings[first + index];
        auto& colour = tiers[index].wallColour;
        check(record.colour.values[0] == colour.red);
        check(record.colour.values[1] == colour.green);
        check(record.colour.values[2] == colour.blue);
        check(record.seed == (std::uint32_t) (empireState % 65536));
        check(record.type == 4);
    }
};

auto tWorldTrade = test("DrawnLandmarks/oneWorldTradeReplacesTheOldBox") = []
{
    auto scene = Scene {oneWorldTradeTile, oneWorldTrade};
    auto& landmark = *Landmarks::findLandmark(oneWorldTrade);
    auto numLooks = Landmarks::LandmarkShape {landmark, terrain()}.looks.size();
    checkIsDrawnOnce(scene, numLooks);
    checkHasNoRoofDetails(scene);

    // Of the city's data, up to the ring that stands on the roof.
    constexpr auto oldRoof = 429.f;
    constexpr auto roof = 416.97f;
    constexpr auto mastTip = 541.32f;
    constexpr auto baseTop = 56.69f;
    check(scene.building.height > oldRoof);
    check(std::abs(scene.whole.walls.bounds.maximum.y - scene.base - roof) < 0.2f);
    check(
        std::abs(scene.whole.groundAndRoofs.bounds.maximum.y - scene.base - mastTip)
        < 0.01f);

    auto numPoints = 0;
    auto numHoles = 0;

    auto checkRoof = [&](PointXZ point)
    {
        auto height = roofHeightAt(scene.whole.groundAndRoofs, point) - scene.base;
        ++numPoints;
        numHoles += height < baseTop - 0.1f;
    };

    forEachPointInside(scene.building, checkRoof);
    check(numPoints > 300);
    check(numHoles == 0);
};

void checkCollisionFollowsTheBase(World::TileKey key, int bin, int numGrounded)
{
    // The Empire State Building's survey has a recess this deep behind the service
    // wing.
    constexpr auto deepestRecess = 1.6f;

    // One World Trade's surveyed corners are up to 0.22 m from a true square's.
    constexpr auto furthestApart = 0.25f;

    auto scene = Scene {key, bin};
    auto footprint = Movement::Footprint {scene.building};
    auto first = indexOf(scene.tile, bin);

    auto numGroundedTiers = std::ranges::count(
        Landmarks::findLandmark(bin)->tiers, 0.f, &Landmarks::Tier::bottom);
    check(numGroundedTiers == numGrounded);

    for (auto& corner: wallCornersOf(scene.whole.walls, first, numGrounded))
    {
        auto point = PointXZ {corner.x, corner.z};
        check(footprint.contains(point)
              || metresToRing(point, footprint.outline) < furthestApart);
    }

    // Just inside every solid edge a roof must be over the walker's head.
    for (auto index = 0; index < footprint.outline.size(); ++index)
    {
        auto from = footprint.outline[index];
        auto to = footprint.outline[(index + 1) % footprint.outline.size()];
        auto width = std::hypot(to.x - from.x, to.z - from.z);

        if (width < 3.f * deepestRecess)
            continue;

        for (auto side: {-1.f, 1.f})
        {
            auto x = (to.z - from.z) / width * side * deepestRecess;
            auto z = (from.x - to.x) / width * side * deepestRecess;
            auto point =
                PointXZ {(from.x + to.x) * 0.5f + x, (from.z + to.z) * 0.5f + z};

            auto roof = roofHeightAt(scene.whole.groundAndRoofs, point) - scene.base;

            if (footprint.contains(point))
                check(roof > 12.f);
        }
    }
}

auto tCollision = test("DrawnLandmarks/collisionFollowsTheDrawnBase") = []
{
    checkCollisionFollowsTheBase(empireStateTile, empireState, 2);
    checkCollisionFollowsTheBase(oneWorldTradeTile, oneWorldTrade, 1);
    checkCollisionFollowsTheBase(chryslerTile, chrysler, 1);
};

auto tStripStyles = test("DrawnLandmarks/stripsHaveTheStyleOfTheirLandmark") = []
{
    using Render::StripStyle;

    auto stylesOf = [](World::TileKey key, int bin)
    {
        auto scene = Scene {key, bin};
        auto& walls = scene.whole.walls;
        auto first = indexOf(scene.tile, bin);
        auto numTiers = Landmarks::findLandmark(bin)->tiers.size();
        auto styles = std::set<StripStyle> {};

        for (auto& wall: walls.walls)
        {
            auto tier = (int) wall.building - first;

            if (tier >= 0 && tier < numTiers && wall.elevation != 0)
                styles.insert(walls.buildings[(int) wall.building].strips);
        }

        return styles;
    };

    check(stylesOf(empireStateTile, empireState)
          == std::set {StripStyle::redFrames});
    check(stylesOf(chryslerTile, chrysler)
          == std::set {StripStyle::ribbedSpandrels,
                       StripStyle::darkSpandrels,
                       StripStyle::marbleSpandrels});
};

auto tChrysler = test("DrawnLandmarks/theChryslerReplacesTheOldBuilding") = []
{
    auto scene = Scene {chryslerTile, chrysler};
    auto& landmark = *Landmarks::findLandmark(chrysler);
    checkIsDrawnOnce(scene, landmark.tiers.size());
    checkHasNoRoofDetails(scene);

    constexpr auto podiumTop = 17.8f;
    auto numPoints = 0;
    auto numHoles = 0;
    auto numLow = 0;

    auto checkRoof = [&](PointXZ point)
    {
        auto roof = roofHeightAt(scene.whole.groundAndRoofs, point) - scene.base;
        ++numPoints;
        numHoles += roof < podiumTop - 0.01f;
        numLow += roof < podiumTop + 0.01f;
    };

    forEachPointInside(scene.building, checkRoof);
    check(numPoints > 200);
    check(numHoles == 0);

    // The light courts and the lower part of the east wing.
    check(numLow > numPoints / 20);
    check(numLow < numPoints / 3);

    // Its survey is up to 0.29 m wider along the slanted party line.
    constexpr auto furthestApart = 0.3f;
    auto drawn = World::Ring {};

    for (auto point: landmark.tiers.front().outline)
        drawn.add(landmark.frame.toWorld(point));

    for (auto point: Movement::Footprint {scene.building}.outline)
        check(metresToRing(point, drawn) < furthestApart);
};

auto tWorldTradeSolid =
    test("DrawnLandmarks/oneWorldTradeIsAsSolidAsItsBaseIsWide") = []
{
    auto scene = Scene {oneWorldTradeTile, oneWorldTrade};
    auto& landmark = *Landmarks::findLandmark(oneWorldTrade);
    auto drawn = World::Ring {};

    for (auto point: landmark.tiers.front().outline)
        drawn.add(landmark.frame.toWorld(point));

    for (auto point: Movement::Footprint {scene.building}.outline)
        check(metresToRing(point, drawn) < 0.5f);
};

auto tFlatironOnce = test("DrawnLandmarks/theFlatironReplacesTheOldBuilding") = []
{
    auto scene = Scene {flatironTile, flatiron};
    checkIsDrawnOnce(scene, Landmarks::findLandmark(flatiron)->tiers.size());
    checkHasNoRoofDetails(scene);

    constexpr auto shopRoof = 4.4f;
    constexpr auto wallTop = 82.51f;
    auto numPoints = 0;
    auto numHigh = 0;
    auto numHoles = 0;
    auto highest = 0.f;

    auto checkRoof = [&](PointXZ point)
    {
        auto roof = roofHeightAt(scene.whole.groundAndRoofs, point) - scene.base;
        ++numPoints;
        numHoles += roof < shopRoof - 0.01f;
        numHigh += roof > wallTop - 0.01f;
        highest = std::max(highest, roof);
    };

    forEachPointInside(scene.building, checkRoof);
    check(numPoints > 50);
    check(numHoles == 0);
    check(numHigh > numPoints * 9 / 10);
    check(std::abs(highest - 91.5f) < 0.01f);
};

auto tFlatironCollision =
    test("DrawnLandmarks/theFlatironIsSolidWhereItsBaseIsDrawn") = []
{
    constexpr auto furthestDrawnBeyondSolid = 0.35f;

    // The survey stands out from the round prow beside the corner shop.
    constexpr auto furthestSolidBeyondDrawn = 0.5f;

    auto scene = Scene {flatironTile, flatiron};
    auto& landmark = *Landmarks::findLandmark(flatiron);
    auto footprint = Movement::Footprint {scene.building};
    auto drawnRings = eacp::Vector<World::Ring> {};

    for (auto& tier: landmark.tiers)
        if (tier.bottom == 0.f)
        {
            auto& ring = drawnRings.create();

            for (auto& corner: tier.outline)
                ring.add(landmark.frame.toWorld(corner));
        }

    check(drawnRings.size() == 2);

    for (auto& ring: drawnRings)
        for (auto& corner: ring)
            check(footprint.contains(corner)
                  || metresToRing(corner, footprint.outline)
                         < furthestDrawnBeyondSolid);

    for (auto& corner: footprint.outline)
    {
        auto isDrawn = [&](const World::Ring& ring)
        {
            return Movement::isInside(ring, corner)
                   || metresToRing(corner, ring) < furthestSolidBeyondDrawn;
        };

        check(std::ranges::any_of(drawnRings, isDrawn));
    }
};

auto tHeard = test("DrawnLandmarks/theLowTowerIsLowInTheSurroundingsToo") = []
{
    auto scene = Scene {bryantCourtTile, bryantCourt};
    auto alone = scene.tile;
    alone.buildings = {scene.building};

    auto facadesAt = [&](float height)
    {
        auto tiles = eacp::Vector<World::Tile> {alone};
        auto ground = Movement::GroundLevels {tiles};
        auto footprints = Movement::Footprints {tiles};
        auto soho = World::Soho {};
        auto surroundings = Surroundings::CitySurroundings {
            {ground, footprints, terrain(), soho, tiles, {}}};

        auto bounds = Movement::PlanBounds::of(scene.building.outline);
        auto beside = PointXZ {bounds.highest.x + 8.f,
                               (bounds.lowest.z + bounds.highest.z) * 0.5f};

        return surroundings.streetSidesAt({beside.x, scene.base + height, beside.z})
            .facades;
    };

    constexpr auto aboveTheRoof = 30.f;
    check(facadesAt(aboveTheRoof) > 0.f);

    Landmarks::correctSizes(alone.buildings);
    check(facadesAt(aboveTheRoof) == 0.f);
    check(facadesAt(2.f) > 0.f);
};
} // namespace DrawnLandmarksTests
