#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace StPatrickTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

constexpr auto cathedralBin = 1081150;
constexpr auto eaves = 31.75f;
constexpr auto ridge = 41.89f;
constexpr auto aisleTop = 15.26f;

const Landmarks::Landmark& cathedral()
{
    return *Landmarks::findLandmark(cathedralBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

bool isNear(double a, double b, double tolerance = 0.01)
{
    return std::abs(a - b) < tolerance;
}

bool isCathedral(const World::Building& building)
{
    return building.bin == cathedralBin;
}

const eacp::Vector<World::Tile>& tilesBelow()
{
    static const auto found = []
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf([](const World::Tile& tile)
                      { return std::ranges::none_of(tile.buildings, isCathedral); });
        return tiles;
    }();

    return found;
}

// The solids alone, with the walls left out.
const Shapes::RoofDetailMesh& solids()
{
    static const auto mesh = []
    {
        auto result = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(result, cathedral(), terrain());
        return result;
    }();

    return mesh;
}

float baseHeight()
{
    return terrain().heightAt(cathedral().frame.centre);
}

// Of the highest solid over a local point, above the terrain at the centre.
float solidHeightAt(PointXZ local)
{
    auto point = cathedral().frame.toWorld(local);
    auto& mesh = solids();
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

        auto ofA = side(b, c);
        auto ofB = side(c, a);
        auto ofC = side(a, b);
        auto [least, most] = std::minmax({ofA, ofB, ofC});
        auto total = ofA + ofB + ofC;

        if ((least < 0.f && most > 0.f) || std::abs(total) < 1e-4f)
            continue;

        highest = std::max(highest, (a.y * ofA + b.y * ofB + c.y * ofC) / total);
    }

    return highest - baseHeight();
}

float slateAt(float fromRidge)
{
    constexpr auto halfRoof = 8.13f;
    return eaves + (ridge - eaves) * (1.f - std::abs(fromRidge) / halfRoof);
}

auto tCross = test("StPatrick/aCrossOfSlateRoofsHasNoGaps") = []
{
    // Of the caps along the ridges, and the gold cross where they meet.
    constexpr auto awayFromTheRidge = 0.3f;
    constexpr auto spacing = 0.77f;
    auto numPoints = 0;

    for (auto across = awayFromTheRidge; across < 7.8f; across += spacing)
        for (auto side: {-across, across})
        {
            for (auto z = -31.5f; z < 58.4f; z += spacing)
            {
                auto height = solidHeightAt({side, z});
                check(height > slateAt(side) - 0.01f);
                numPoints += isNear(height, slateAt(side));
            }

            for (auto x = -22.6f; x < 22.7f; x += spacing)
                check(solidHeightAt({x, side}) > slateAt(side) - 0.01f);
        }

    check(numPoints > 1000);
};

auto tCorners = test("StPatrick/theCornersOfTheCrossAreLow") = []
{
    // Between the flying buttresses.
    constexpr auto bayMiddles =
        std::array {18.695f, 25.445f, 32.195f, 38.945f, 45.695f};

    for (auto z: bayMiddles)
        for (auto x: {-16.f, -12.f, 12.f, 16.f})
        {
            auto height = solidHeightAt({x, z});
            check(height > aisleTop);
            check(height < 19.f);
        }

    for (auto z: {-12.f, 12.f})
        for (auto x: {-21.f, 21.f})
            check(solidHeightAt({x, z}) < 19.f);
};

auto tCovered = test("StPatrick/everyWallIsUnderARoof") = []
{
    constexpr auto spacing = 1.3f;
    auto numPoints = 0;
    auto numOpen = 0;

    for (auto& tier: cathedral().tiers)
    {
        auto bounds = Movement::PlanBounds::of(tier.outline);

        for (auto x = bounds.lowest.x + 0.1f; x < bounds.highest.x; x += spacing)
            for (auto z = bounds.lowest.z + 0.1f; z < bounds.highest.z; z += spacing)
                if (Movement::isInside(tier.outline, {x, z}))
                {
                    ++numPoints;
                    numOpen += solidHeightAt({x, z}) < tier.top - 0.001f;
                }
    }

    check(numPoints > 2000);
    check(numOpen == 0);
};

auto tWalls = test("StPatrick/theWallsAreBlankAndFaceOutwards") = []
{
    for (auto& tier: cathedral().tiers)
    {
        check(tier.top > tier.bottom);
        check(tier.faces.size() == tier.outline.size());
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);

        for (auto& face: tier.faces)
            check(face.frontage == Shapes::Frontage::partyWall);
    }
};

auto tCrossing = test("StPatrick/aCrossStandsWhereTheRoofsMeet") = []
{ check(isNear(solidHeightAt({0.02f, 0.03f}), 46.03)); };

constexpr auto towerAcross = 12.48f;
constexpr auto towerMiddle = 53.7f;

auto tSpires = test("StPatrick/theCrossesOnTheSpiresAre122MetresAboveTheSea") = []
{
    for (auto x: {-towerAcross, towerAcross})
        check(isNear(solidHeightAt({x + 0.02f, towerMiddle + 0.03f}) + baseHeight(),
                     122.0,
                     0.05));

    auto highest = std::ranges::max(
        solids().vertices, {}, [](auto& vertex) { return vertex.position.y; });
    check(isNear(highest.position.y - baseHeight(), 100.43));
};

auto tTaper = test("StPatrick/theSpiresTaperEvenlyAboveTheirTowers") = []
{
    constexpr auto foot = 57.91f;
    constexpr auto top = 97.71f;

    // From the axis to the middle of the side towards Fifth Avenue.
    constexpr auto wallAtFoot = 4.786f;
    constexpr auto wallAtTop = 0.259f;

    // The dark slits stand out from the stone.
    constexpr auto slit = 0.6f;

    for (auto x: {-towerAcross, towerAcross})
    {
        for (auto out = 0.8f; out < 4.3f; out += 0.1f)
        {
            auto height =
                top - (top - foot) * (out - wallAtTop) / (wallAtFoot - wallAtTop);
            check(
                isNear(solidHeightAt({x + 0.01f, towerMiddle + out}), height, slit));
        }

        for (auto corner: {-4.5f, 4.5f})
            check(solidHeightAt({x + corner, towerMiddle + corner}) > 50.f);
    }
};

auto tFrontJoins = test("StPatrick/theFrontJoinsTheNaveWithoutGaps") = []
{
    constexpr auto spacing = 0.31f;

    for (auto x = -17.3f; x < 17.35f; x += spacing)
        for (auto z = 48.85f; z < 58.6f; z += spacing)
        {
            auto isTower = std::abs(x) > 7.6f;
            check(solidHeightAt({x, z}) > (isTower ? 41.45f : slateAt(x) - 0.01f));
        }

    for (auto x = -7.5f; x < 7.6f; x += spacing)
        check(solidHeightAt({x, 58.55f}) > 34.f);
};

auto tInPlace = test("StPatrick/standsWhereTheSurveyHasIt") = []
{
    // Metres that the surveyed walls and the walls of the model are apart.
    constexpr auto furthestApart = 1.5f;

    check(tilesBelow().size() == 1);

    auto& buildings = tilesBelow().front().buildings;
    auto footprint =
        Movement::Footprint {*std::ranges::find_if(buildings, isCathedral)};

    for (auto& tier: cathedral().tiers)
        for (auto corner: tier.outline)
        {
            auto [x, z] = cathedral().frame.toWorld(corner);
            auto isInSurvey = false;

            for (auto east: {-furthestApart, 0.f, furthestApart})
                for (auto south: {-furthestApart, 0.f, furthestApart})
                    isInSurvey |= footprint.contains({x + east, z + south});

            check(isInSurvey);
        }
};

auto tDrawnOnce = test("StPatrick/replacesTheOldBox") = []
{
    auto colours = City::BuildingColours::embedded();
    auto tile = tilesBelow().front();
    auto whole = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(std::ranges::count_if(tile.buildings, isCathedral) == 1);
    tile.buildings.eraseIf(isCathedral);
    auto others = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(whole.walls.buildings.size()
          == others.walls.buildings.size() + cathedral().tiers.size());

    auto numTriangles =
        (whole.groundAndRoofs.indices.size() - others.groundAndRoofs.indices.size()
         + whole.walls.indices.size() - others.walls.indices.size())
        / 3;
    check(numTriangles > solids().indices.size() / 3);
    check(numTriangles < 25000);
};

// Walks along the cathedral's own axes for longer than it takes to reach a wall.
PointXZ endOfWalk(PointXZ start, double yaw)
{
    constexpr auto frame = 1.0 / 60.0;
    constexpr auto numFrames = 600;

    static const auto world = []
    {
        constexpr auto furthest = 2 * World::TileKey::sizeInMetres;

        auto centre = cathedral().frame.centre;
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf(
            [&](const World::Tile& tile)
            {
                auto [x, z] = tile.key.origin();
                return std::abs(x - centre.x) > furthest
                       || std::abs(z - centre.z) > furthest;
            });

        for (auto& tile: tiles)
        {
            tile.buildings.eraseIf([](auto& building)
                                   { return !isCathedral(building); });
            Landmarks::openStreetLevel(tile.buildings);
        }

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    auto& place = cathedral().frame;
    auto [x, z] = place.toWorld(start);
    auto walker = Movement::Walker {world, {x, z}};

    for (auto index = 0; index < numFrames; ++index)
        walker.update(world, {.forward = 1.0, .yaw = yaw - place.turn}, frame);

    auto position = walker.getPosition();
    auto east = (float) position.x - place.centre.x;
    auto south = (float) position.z - place.centre.z;
    auto cosine = std::cos(place.turn);
    auto sine = std::sin(place.turn);

    return {east * cosine - south * sine, east * sine + south * cosine};
}

auto tSolid = test("StPatrick/aWalkerIsStoppedByItsWalls") = []
{
    constexpr auto towardsMadison = 0.0;
    constexpr auto towardsFifth = std::numbers::pi;
    constexpr auto towards50th = std::numbers::pi * 0.5;
    constexpr auto towards51st = -towards50th;

    constexpr auto depth = 0.65f + (float) Movement::CollisionWorld::wallClearance;
    constexpr auto nearly = 0.03f;

    check(isNear(endOfWalk({28.f, 0.f}, towards51st).x, 23.f + depth, nearly));
    check(isNear(endOfWalk({-28.f, 0.f}, towards50th).x, -23.f - depth, nearly));
    check(isNear(endOfWalk({25.f, 30.f}, towards51st).x, 18.83f + depth, nearly));
    check(isNear(endOfWalk({-25.f, -25.f}, towards50th).x, -18.39f - depth, nearly));
    check(isNear(endOfWalk({12.f, -50.f}, towards51st).x, 5.22f + depth, nearly));

    constexpr auto chapelEnd = -53.47f - 5.22f * 0.95106f;
    check(
        isNear(endOfWalk({0.f, -64.f}, towardsFifth).z, chapelEnd - depth, nearly));

    // At the lowest of the front's steps, which have no wall to stand before.
    constexpr auto steps = 66.44f + (float) Movement::CollisionWorld::wallClearance;

    for (auto x: {-19.f, -towerAcross, -7.6f, 0.f, 7.6f, towerAcross, 19.f})
        check(isNear(endOfWalk({x, 72.f}, towardsMadison).z, steps, nearly));

    constexpr auto towerSide = 17.38f + depth;
    check(isNear(endOfWalk({24.f, 54.f}, towards51st).x, towerSide, nearly));
    check(isNear(endOfWalk({-24.f, 54.f}, towards50th).x, -towerSide, nearly));
};
} // namespace StPatrickTests
