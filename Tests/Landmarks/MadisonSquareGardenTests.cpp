#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <EACPModels/Maths/Bounds.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace MadisonSquareGardenTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using World::PointXZ;

constexpr auto gardenBin = 1082908;
constexpr auto gardenTile = World::TileKey {-7, -19};

constexpr auto drumRadius = 63.74f;
constexpr auto ringRadius = 64.92f;
constexpr auto ringTop = 45.72f;
constexpr auto towerFront = 72.73f;

// The towers on the corners, those over the two entrances, and the hall to Penn 2.
constexpr auto numGlassBlocks = 4 + 2 + 1;

const Landmarks::Landmark& garden()
{
    return *Landmarks::findLandmark(gardenBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

float base()
{
    return terrain().heightAt(garden().frame.centre);
}

// Radians from downtown towards east, around the drum's axis.
PointXZ worldAt(float turn, float radius, float across = 0.f)
{
    auto local =
        Landmarks::Frame {garden().solidsAxis, turn}.toWorld({across, radius});
    return garden().frame.toWorld(local);
}

float metresFromAxis(PointXZ point)
{
    auto [x, z] = garden().frame.toWorld(garden().solidsAxis);
    return std::hypot(point.x - x, point.z - z);
}

const World::Tile& surveyedTile()
{
    static const auto tile = World::TileArchive::embedded().load(gardenTile);
    return tile;
}

// The Garden's tile and those around it.
eacp::Vector<World::Tile> neighbourhood()
{
    auto archive = World::TileArchive::embedded();
    auto tiles = eacp::Vector<World::Tile> {};

    for (auto i: {-1, 0, 1})
        for (auto j: {-1, 0, 1})
            tiles.add(archive.load({gardenTile.i + i, gardenTile.j + j}));

    return tiles;
}

City::TileMeshes meshesOf(const World::Tile& tile)
{
    static const auto colours = City::BuildingColours::embedded();
    return City::meshesOf({tile, {}, {}}, terrain(), colours);
}

const Shapes::RoofDetailMesh& allSolids()
{
    static const auto shared = []
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, garden(), terrain());
        return mesh;
    }();

    return shared;
}

// One per solid, with all its copies.
eacp::Vector<Shapes::RoofDetailMesh> solidMeshes()
{
    auto meshes = eacp::Vector<Shapes::RoofDetailMesh> {};

    auto addEach = [&](const eacp::Vector<Landmarks::Solid>& solids,
                       const Landmarks::Frame& local)
    {
        auto axis = Landmarks::Frame {garden().frame.toWorld(local.centre),
                                      garden().frame.turn + local.turn};

        for (auto& solid: solids)
            Landmarks::addSolids(meshes.create(), {solid}, axis, base());
    };

    addEach(garden().solids, {garden().solidsAxis, 0.f});

    for (auto& group: garden().solidGroups)
        for (auto& place: group.places)
            addEach(group.solids, place);

    return meshes;
}

using Triangle = std::array<Vec3, 3>;

template <typename Mesh>
Triangle triangleOf(const Mesh& mesh, int first)
{
    auto corner = [&](int index)
    { return mesh.vertices[(int) mesh.indices[first + index]].position; };

    return {corner(0), corner(1), corner(2)};
}

bool hasNoOpenEdges(const Shapes::RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corners = triangleOf(mesh, first);
        auto positionOf = [&](std::size_t corner)
        {
            auto& [x, y, z] = corners[corner % 3];
            return Position {x, y, z};
        };

        for (auto corner = std::size_t {}; corner < 3; ++corner)
        {
            ++edges[{positionOf(corner), positionOf(corner + 1)}];
            --edges[{positionOf(corner + 1), positionOf(corner)}];
        }
    }

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

// Of the highest triangle over the point, above the landmark's base.
template <typename Mesh>
float topAt(const Mesh& mesh, PointXZ point)
{
    auto highest = std::numeric_limits<float>::lowest();

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto [a, b, c] = triangleOf(mesh, first);

        auto side = [&](const Vec3& from, const Vec3& to)
        {
            return (to.x - from.x) * (point.z - from.z)
                   - (to.z - from.z) * (point.x - from.x);
        };

        auto ofA = side(b, c);
        auto ofB = side(c, a);
        auto ofC = side(a, b);
        auto [least, most] = std::minmax({ofA, ofB, ofC});
        auto total = ofA + ofB + ofC;

        if ((least >= 0.f || most <= 0.f) && total != 0.f)
            highest = std::max(highest, (a.y * ofA + b.y * ofB + c.y * ofC) / total);
    }

    return highest - base();
}

auto tPlace = test("MadisonSquareGarden/standsOnTheSurveyedOutline") = []
{
    constexpr auto furthestApart = 3.f;
    auto isGarden = [](const World::Building& building)
    { return building.bin == gardenBin; };

    auto& buildings = surveyedTile().buildings;
    check(std::ranges::count_if(buildings, isGarden) == 1);

    auto& outline = std::ranges::find_if(buildings, isGarden)->outline;

    for (auto turn = 0.f; turn < eacp::Maths::twoPi; turn += 0.1f)
        check(Shapes::isInside(outline, worldAt(turn, drumRadius - furthestApart)));
};

auto tClosed = test("MadisonSquareGarden/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto& mesh: solidMeshes())
    {
        check(hasNoOpenEdges(mesh));

        auto anchor = mesh.vertices[0].position;
        auto volume = 0.0;
        auto numWrong = 0;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangleOf(mesh, first);
            auto facing = eacp::Maths::normalize(cross(b - a, c - a));
            volume += dot(a - anchor, cross(b - anchor, c - anchor)) / 6.0;

            for (auto corner = 0; corner < 3; ++corner)
            {
                auto& vertex = mesh.vertices[(int) mesh.indices[first + corner]];
                numWrong += dot(vertex.normal, facing) < 0.9f;
            }
        }

        check(volume > 0.0);
        check(numWrong == 0);
    }
};

auto tTowers = test("MadisonSquareGarden/itsGlassWallsFaceOutwards") = []
{
    check(garden().tiers.size() == numGlassBlocks);

    for (auto& tier: garden().tiers)
    {
        check(tier.outline.size() == 4);
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
    }
};

auto tNoWindows = test("MadisonSquareGarden/theDrumHasNoWindows") = []
{
    auto drawn = Shapes::BuildingMesh {};
    auto records = eacp::Vector<Shapes::WallRecord> {};
    Landmarks::LandmarkShape {garden(), terrain()}.addTo(drawn, records, 0);
    check(records.size() == numGlassBlocks * 4);

    // Only the glass blocks have walls that windows are drawn on, and what shows of
    // those is out in front of the drum.
    for (auto first = 0; first < drawn.wallVertices.size(); first += 4)
    {
        auto& from = drawn.wallVertices[first];
        auto& to = drawn.wallVertices[first + 1];
        auto middle = PointXZ {(from.x + to.x) * 0.5f, (from.z + to.z) * 0.5f};
        auto radius = metresFromAxis(middle);
        auto isHiddenBack = radius < drumRadius - 1.f;
        check(isHiddenBack || radius > ringRadius);
    }
};

auto tDrumCloses = test("MadisonSquareGarden/theDrumHasNoGapsAllRound") = []
{
    constexpr auto height = 41.f;
    auto& mesh = allSolids();

    auto stopsRay = [&](float turn)
    {
        auto outside = worldAt(turn, ringRadius + 1.f);
        auto inside = worldAt(turn, drumRadius - 0.1f);
        auto start = Vec3 {outside.x, base() + height, outside.z};
        auto way = Vec3 {inside.x, base() + height, inside.z} - start;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangleOf(mesh, first);
            auto ofC = dot(way, cross(a - start, b - start));
            auto ofA = dot(way, cross(b - start, c - start));
            auto ofB = dot(way, cross(c - start, a - start));
            auto reach = dot(cross(b - a, c - a), way);

            // Seen from its front.
            if (ofA > 0.f || ofB > 0.f || ofC > 0.f || reach >= 0.f)
                continue;

            auto share = dot(cross(b - a, c - a), a - start) / reach;

            if (share > 0.f && share < 1.f)
                return true;
        }

        return false;
    };

    auto numGaps = 0;

    for (auto turn = 0.0123f; turn < eacp::Maths::twoPi; turn += 0.031f)
        numGaps += !stopsRay(turn);

    check(numGaps == 0);
};

auto tHollow = test("MadisonSquareGarden/theRoofIsHollowFromAbove") = []
{
    auto drawn = meshesOf(surveyedTile()).groundAndRoofs;

    for (auto turn: {0.2f, 1.7f, 3.3f, 4.9f})
    {
        auto last = topAt(drawn, worldAt(turn, 10.f));
        check(last > 38.f);
        check(last < 40.f);

        for (auto radius: {30.f, 45.f, 60.f})
        {
            auto next = topAt(drawn, worldAt(turn, radius));
            check(next > last);
            check(next < ringTop - 0.5f);
            last = next;
        }

        check(std::abs(topAt(drawn, worldAt(turn, 64.4f)) - ringTop) < 0.01f);
    }

    check(topAt(drawn, worldAt(0.f, 0.f)) < ringTop - 5.f);
};

auto tGround = test("MadisonSquareGarden/meetsTheGroundAllRound") = []
{
    constexpr auto foundation = 0.6f;
    auto numAtTheFoot = 0;

    for (auto& vertex: allSolids().vertices)
    {
        auto& [x, y, z] = vertex.position;

        if (y > base() - foundation + 0.01f)
            continue;

        ++numAtTheFoot;
        check(terrain().heightAt({x, z}) > y + 0.2f);
    }

    check(numAtTheFoot > 1000);

    auto walls = Shapes::BuildingMesh {};
    auto records = eacp::Vector<Shapes::WallRecord> {};
    Landmarks::LandmarkShape {garden(), terrain()}.addTo(walls, records, 0);

    for (auto first = 0; first < walls.wallVertices.size(); first += 4)
        for (auto corner: {0, 1})
        {
            auto& vertex = walls.wallVertices[first + corner];
            check(vertex.y < terrain().heightAt({vertex.x, vertex.z}));
        }
};

auto tBars = test("MadisonSquareGarden/theOpenEndsOfTheBarsAreHidden") = []
{
    auto parts = solidMeshes();

    auto isInside = [](const Shapes::RoofDetailMesh& mesh, const Vec3& point)
    {
        auto halfAngles = 0.0;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto [a, b, c] = triangleOf(mesh, first);
            a = a - point;
            b = b - point;
            c = c - point;
            auto toA = eacp::Maths::length(a);
            auto toB = eacp::Maths::length(b);
            auto toC = eacp::Maths::length(c);
            halfAngles += std::atan2(dot(a, cross(b, c)),
                                     toA * toB * toC + dot(a, b) * toC
                                         + dot(b, c) * toA + dot(c, a) * toB);
        }

        return halfAngles > eacp::Maths::radians(180.f);
    };

    auto axis = Landmarks::Frame {garden().frame.toWorld(garden().solidsAxis),
                                  garden().frame.turn};
    auto ends = std::map<std::array<float, 3>, int> {};

    for (auto& bar: garden().thinBars)
        for (auto& end: {bar.from, bar.to})
            ++ends[{end.x, end.y, end.z}];

    auto numLoose = 0;

    for (auto& [end, uses]: ends)
    {
        // Two bars of a cable meet here.
        if (uses > 1)
            continue;

        auto [x, z] = axis.toWorld({end[0], end[2]});
        auto point = Vec3 {x, base() + end[1], z};
        auto isHidden = point.y < terrain().heightAt({x, z});

        for (auto part = 0; part < parts.size() && !isHidden; ++part)
            isHidden = isInside(parts[part], point);

        numLoose += !isHidden;
    }

    check(!garden().thinBars.empty());
    check(numLoose == 0);
};

auto tSize = test("MadisonSquareGarden/isAsHighAndWideAsTheOriginal") = []
{
    auto& mesh = allSolids();
    auto highest = std::numeric_limits<float>::lowest();
    auto furthestHighUp = 0.f;

    for (auto& vertex: mesh.vertices)
    {
        auto& [x, y, z] = vertex.position;
        highest = std::max(highest, y - base());

        if (y - base() > ringTop - 0.01f)
            furthestHighUp = std::max(furthestHighUp, metresFromAxis({x, z}));
    }

    // The units on the ring.
    check(std::abs(highest - 45.878f) < 0.01f);
    check(std::abs(furthestHighUp - ringRadius) < 0.01f);
    check(mesh.indices.size() / 3 < 8000);
};

auto tNoHoles = test("MadisonSquareGarden/leavesNoHoleInTheGround") = []
{
    auto drawn = eacp::Vector<Render::Mesh> {};

    for (auto& tile: neighbourhood())
        drawn.add(meshesOf(tile).groundAndRoofs);

    auto isHole = [&](PointXZ point)
    {
        return std::ranges::none_of(
            drawn, [&](const auto& mesh) { return topAt(mesh, point) > -0.5f; });
    };

    auto& outline =
        std::ranges::find(surveyedTile().buildings, gardenBin, &World::Building::bin)
            ->outline;
    auto numPoints = 0;
    auto numHoles = 0;

    for (auto x = -76.f; x < 100.f; x += 2.f)
        for (auto z = -65.f; z < 65.f; z += 2.f)
        {
            auto point = garden().frame.toWorld({x, z});

            if (!Shapes::isInside(outline, point))
                continue;

            ++numPoints;
            numHoles += isHole(point);
        }

    check(numPoints > 3000);
    check(numHoles == 0);
};

auto tStopped = test("MadisonSquareGarden/itsWallsStopAWalker") = []
{
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto frame = 1.0 / 60.0;
    constexpr auto walk = 15.0;

    auto tiles = neighbourhood();
    auto numWalls = 0;

    for (auto& tile: tiles)
    {
        Landmarks::openStreetLevel(tile.buildings);
        numWalls += (int) std::ranges::count(
            tile.buildings, gardenBin, &World::Building::bin);
    }

    // The drum, the headhouse and the glass blocks.
    check(numWalls == 2 + numGlassBlocks);

    auto world = Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                           Movement::Footprints {tiles},
                                           World::Terrain::embedded()};

    auto radiusReached = [&](float turn)
    {
        auto [x, z] = worldAt(turn, 82.f);
        auto walker = Movement::Walker {world, {x, z}};
        auto input = Movement::WalkerInput {
            .forward = 1.0, .yaw = -(double) (turn + garden().frame.turn)};
        auto numFrames =
            (int) std::ceil(1.5 * walk / (Movement::Walker::walkSpeed * frame));

        for (auto index = 0; index < numFrames; ++index)
            walker.update(world, input, frame);

        return metresFromAxis(walker.getPosition().rounded());
    };

    for (auto side: {0.f, eacp::Maths::pi})
    {
        auto atDrum = radiusReached(side);
        check(atDrum > drumRadius + clearance);
        check(atDrum < ringRadius + clearance + 0.3f);
    }

    for (auto corner: {0.5f, 1.5f, 2.5f, 3.5f})
    {
        auto atTower = radiusReached(eacp::Maths::halfPi * corner);
        check(std::abs(atTower - towerFront - clearance) < 0.15f);
    }

    constexpr auto headhouseFront = 73.707f;
    auto onEighthAvenue = radiusReached(-eacp::Maths::halfPi);
    check(std::abs(onEighthAvenue - headhouseFront - clearance) < 0.15f);
};

template <typename Vertices>
auto positionsOf(const Vertices& vertices)
{
    auto positions = std::multiset<std::array<float, 3>> {};

    for (auto& vertex: vertices)
        positions.insert({vertex.position.x, vertex.position.y, vertex.position.z});

    return positions;
}

auto tRest = test("MadisonSquareGarden/theRestOfTheCityStaysTheSame") = []
{
    auto isGarden = [](const World::Building& building)
    { return building.bin == gardenBin; };

    for (auto& tile: World::TileArchive::embedded().loadAll())
        check(std::ranges::count_if(tile.buildings, isGarden)
              == (tile.key == gardenTile ? 1 : 0));

    auto others = surveyedTile();
    others.buildings.eraseIf(isGarden);

    auto drawn = meshesOf(surveyedTile());
    auto without = meshesOf(others);

    auto allWalls = positionsOf(drawn.walls.vertices);
    auto otherWalls = positionsOf(without.walls.vertices);
    constexpr auto numGlassCorners = numGlassBlocks * 4 * 4;
    check(allWalls.size() == otherWalls.size() + numGlassCorners);
    check(std::ranges::includes(allWalls, otherWalls));

    auto rest = positionsOf(without.groundAndRoofs.vertices);
    auto all = positionsOf(drawn.groundAndRoofs.vertices);
    check(all.size() > rest.size());
    check(std::ranges::includes(all, rest));

    check(drawn.roofDetails.waterTanks.vertices.size()
          == without.roofDetails.waterTanks.vertices.size());
    check(drawn.roofDetails.openParapets.size()
          == without.roofDetails.openParapets.size());
    check(drawn.roofDetails.joinedParapets.size()
          == without.roofDetails.joinedParapets.size());
};
} // namespace MadisonSquareGardenTests
