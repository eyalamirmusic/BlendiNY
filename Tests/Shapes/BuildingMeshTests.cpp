#include <blendiny/Shapes/BuildingMesh.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

using namespace nano;
using namespace blendiny;

namespace BuildingMeshTests
{
using GroundHeight = float (*)(World::PointXZ);

constexpr auto flatGround = 5.f;

float flat(World::PointXZ)
{
    return flatGround;
}

float risingEastwards(World::PointXZ point)
{
    return flatGround + point.x * 0.1f;
}

// A grid over 80 m around the origin, with a sample every 4 m.
World::Terrain terrainOf(GroundHeight heightAt)
{
    constexpr auto spacing = 4;
    constexpr auto numSamples = 21;
    constexpr auto corner = -40;

    auto relief = eacp::Vector<std::uint8_t> {};

    auto write = [&](int value, int numBytes)
    {
        for (auto byte = 0; byte < numBytes; ++byte)
            relief.add((std::uint8_t) ((std::uint32_t) value >> (8 * byte)));
    };

    for (auto field: {0x31594e43, corner, corner, numSamples, numSamples, spacing})
        write(field, 4);

    for (auto row = 0; row < numSamples; ++row)
        for (auto column = 0; column < numSamples; ++column)
        {
            auto point = World::PointXZ {(float) (corner + column * spacing),
                                         (float) (corner + row * spacing)};
            write((int) std::lround(heightAt(point) * 100.f), 2);
        }

    return World::Terrain {{relief.getVector().data(), relief.size()}};
}

bool isNear(double value, double expected, double tolerance = 0.001)
{
    return std::abs(value - expected) <= tolerance;
}

World::Ring squareAround(World::PointXZ centre, float halfSize)
{
    auto [x, z] = centre;

    return {{x - halfSize, z - halfSize},
            {x - halfSize, z + halfSize},
            {x + halfSize, z + halfSize},
            {x + halfSize, z - halfSize}};
}

World::Building boxBuilding(float halfSize = 10.f)
{
    auto building = World::Building {};
    building.height = 20.f;
    building.outline = squareAround({}, halfSize);
    return building;
}

Shapes::BuildingMesh meshOf(const World::Building& building,
                            const World::Terrain& terrain)
{
    auto mesh = Shapes::BuildingMesh {};
    addBuilding(mesh, Shapes::prismsOf(building, terrain), terrain);
    return mesh;
}

struct Vec
{
    auto operator<=>(const Vec&) const = default;

    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

Vec minus(Vec a, Vec b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

double dot(Vec a, Vec b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec cross(Vec a, Vec b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Triangle
{
    Vec scaledNormal() const { return cross(minus(b, a), minus(c, a)); }

    Vec a;
    Vec b;
    Vec c;
    Vec normal;
    std::uint32_t part = 0;
    bool isRoof = false;
};

template <typename Vertex>
Vec positionOf(const Vertex& vertex)
{
    return {vertex.x, vertex.y, vertex.z};
}

template <typename Vertex>
Triangle triangleAt(const eacp::Vector<Vertex>& vertices,
                    const eacp::Vector<std::uint32_t>& indices,
                    int first)
{
    auto& vertex = vertices[indices[first]];

    return {positionOf(vertex),
            positionOf(vertices[indices[first + 1]]),
            positionOf(vertices[indices[first + 2]]),
            {vertex.normalX, vertex.normalY, vertex.normalZ}};
}

eacp::Vector<Triangle> trianglesOf(const Shapes::BuildingMesh& mesh)
{
    auto triangles = eacp::Vector<Triangle> {};

    for (auto first = 0; first < mesh.wallIndices.size(); first += 3)
    {
        auto triangle = triangleAt(mesh.wallVertices, mesh.wallIndices, first);
        auto wall = mesh.wallVertices[mesh.wallIndices[first]].wall;
        triangle.part = mesh.walls[wall].part;
        triangles.add(triangle);
    }

    for (auto first = 0; first < mesh.roofIndices.size(); first += 3)
    {
        auto triangle = triangleAt(mesh.roofVertices, mesh.roofIndices, first);
        triangle.part = mesh.roofVertices[mesh.roofIndices[first]].part;
        triangle.isRoof = true;
        triangles.add(triangle);
    }

    return triangles;
}

bool facesItsNormal(const Triangle& triangle)
{
    auto scaled = triangle.scaledNormal();
    auto length = std::sqrt(dot(scaled, scaled));
    return dot(scaled, triangle.normal) > length * 0.999;
}

bool everyTriangleFacesItsNormal(const Shapes::BuildingMesh& mesh)
{
    return std::ranges::all_of(trianglesOf(mesh), facesItsNormal);
}

// The missing underside adds nothing when `floor` is its height.
double
    signedVolume(const Shapes::BuildingMesh& mesh, std::uint32_t part, double floor)
{
    auto origin = Vec {0.0, floor, 0.0};
    auto volume = 0.0;

    for (auto& triangle: trianglesOf(mesh))
        if (triangle.part == part)
            volume +=
                dot(minus(triangle.a, origin),
                    cross(minus(triangle.b, origin), minus(triangle.c, origin)))
                / 6.0;

    return volume;
}

// Every triangle side has a neighbour running the other way, except along the
// missing underside at `floor`.
bool isClosedAbove(const Shapes::BuildingMesh& mesh,
                   std::uint32_t part,
                   double floor)
{
    auto balance = std::map<std::pair<Vec, Vec>, int> {};

    auto addSide = [&](Vec from, Vec to)
    {
        if (from < to)
            ++balance[{from, to}];
        else
            --balance[{to, from}];
    };

    for (auto& triangle: trianglesOf(mesh))
    {
        if (triangle.part != part)
            continue;

        addSide(triangle.a, triangle.b);
        addSide(triangle.b, triangle.c);
        addSide(triangle.c, triangle.a);
    }

    return std::ranges::all_of(balance,
                               [&](auto& entry)
                               {
                                   auto& [side, count] = entry;
                                   auto isOnFloor = isNear(side.first.y, floor)
                                                    && isNear(side.second.y, floor);
                                   return count == 0 || isOnFloor;
                               });
}

auto tBox = test("BuildingMesh/boxIsClosedAndFacesOut") = []
{
    auto mesh = meshOf(boxBuilding(), terrainOf(flat));
    auto floor = flatGround - 0.35;

    check(mesh.numParts == 1);
    check(mesh.walls.size() == 4);
    check(mesh.wallVertices.size() == 16);
    check(mesh.wallIndices.size() == 24);
    check(mesh.roofVertices.size() == 4);
    check(mesh.roofIndices.size() == 6);

    check(everyTriangleFacesItsNormal(mesh));
    check(isClosedAbove(mesh, 0, floor));
    check(isNear(signedVolume(mesh, 0, floor), 20.0 * 20.0 * 20.35, 0.05));

    for (auto& vertex: mesh.wallVertices)
        check(vertex.x * vertex.normalX + vertex.z * vertex.normalZ > 0.f);
};

auto tWalls = test("BuildingMesh/wallsDescribeTheirEdge") = []
{
    auto building = boxBuilding();
    auto mesh = meshOf(building, terrainOf(flat));

    for (auto index = 0; index < mesh.walls.size(); ++index)
    {
        auto& wall = mesh.walls[index];
        check(wall.part == 0);
        check(wall.ring == Shapes::Wall::outlineRing);
        check(wall.edge == index);
        check(isNear(wall.width, 20.0));
        check(isNear(wall.bottom, flatGround - 0.35));
        check(isNear(wall.top, flatGround + 20.0));

        auto* corners = &mesh.wallVertices[index * 4];
        check(corners[0].x == building.outline[index].x);
        check(corners[0].z == building.outline[index].z);

        for (auto corner = 0; corner < 4; ++corner)
        {
            auto isAtEnd = corner == 1 || corner == 2;
            auto isAtTop = corner >= 2;
            check(corners[corner].wall == (std::uint32_t) index);
            check(corners[corner].along == (isAtEnd ? wall.width : 0.f));
            check(corners[corner].y == (isAtTop ? wall.top : wall.bottom));
        }
    }
};

auto tReversed = test("BuildingMesh/reversedRingsKeepTheirSurveyedEdges") = []
{
    auto building = boxBuilding();
    std::ranges::reverse(building.outline);
    building.outline[0].x += 5.f;
    building.holes = {squareAround({}, 2.f)};
    building.holes[0][0].x -= 1.f;

    auto mesh = meshOf(building, terrainOf(flat));
    check(mesh.walls.size() == 8);

    for (auto index = 0; index < mesh.walls.size(); ++index)
    {
        auto& wall = mesh.walls[index];
        auto isOutline = wall.ring == Shapes::Wall::outlineRing;
        auto& ring = isOutline ? building.outline : building.holes[wall.ring];
        auto& from = mesh.wallVertices[index * 4];
        auto& to = mesh.wallVertices[index * 4 + 1];

        check(to.x == ring[wall.edge].x && to.z == ring[wall.edge].z);

        auto end = ring[(wall.edge + 1) % ring.size()];
        check(from.x == end.x && from.z == end.z);
    }
};

auto tCourtyard = test("BuildingMesh/courtyardIsCutOutOfTheSolid") = []
{
    auto building = boxBuilding();
    building.holes = {squareAround({}, 4.f)};

    auto mesh = meshOf(building, terrainOf(flat));
    auto floor = flatGround - 0.35;

    check(mesh.walls.size() == 8);
    check(mesh.walls[4].ring == 0);
    check(everyTriangleFacesItsNormal(mesh));
    check(isClosedAbove(mesh, 0, floor));
    check(isNear(signedVolume(mesh, 0, floor), (400.0 - 64.0) * 20.35, 0.05));

    for (auto& vertex: mesh.wallVertices)
    {
        auto outwards = vertex.x * vertex.normalX + vertex.z * vertex.normalZ;
        auto isCourtyard = mesh.walls[vertex.wall].ring == 0;
        check(isCourtyard ? outwards < 0.f : outwards > 0.f);
    }
};

auto tTower = test("BuildingMesh/higherPartStandsOnTheLowerRoof") = []
{
    auto building = boxBuilding();
    auto podium = World::RoofSection {12.f, 0.f, building.outline, {}};
    auto tower = World::RoofSection {40.f, 12.f, squareAround({2.f, 0.f}, 5.f), {}};
    building.roofSurvey = eacp::Vector<World::RoofSection> {podium, tower};

    auto terrain = terrainOf(risingEastwards);
    auto prisms = Shapes::prismsOf(building, terrain);
    auto mesh = meshOf(building, terrain);
    auto podiumRoof = flatGround + 12.0;
    auto towerFloor = podiumRoof - 0.05;

    check(!prisms[0].surveySection);
    check(prisms[1].surveySection == 1);
    check(mesh.numParts == 2);
    check(mesh.walls.size() == 8);
    check(everyTriangleFacesItsNormal(mesh));
    check(isClosedAbove(mesh, 1, towerFloor));
    check(isNear(signedVolume(mesh, 1, towerFloor), 100.0 * 28.05, 0.05));

    for (auto index = 4; index < 8; ++index)
    {
        check(mesh.walls[index].part == 1);
        check(isNear(mesh.walls[index].bottom, towerFloor));
        check(isNear(mesh.walls[index].top, flatGround + 40.0));
    }

    for (auto& vertex: mesh.roofVertices)
        check(isNear(vertex.y, vertex.part == 0 ? podiumRoof : flatGround + 40.0));
};

struct HeightRange
{
    float bottom = 1e9f;
    float top = -1e9f;
};

// Of the walls along x = `x` that pass z = `z`.
eacp::Vector<HeightRange>
    wallsCrossing(const Shapes::BuildingMesh& mesh, float x, float z)
{
    auto ranges = eacp::Vector<HeightRange> {};

    for (auto index = 0; index < mesh.walls.size(); ++index)
    {
        auto& from = mesh.wallVertices[index * 4];
        auto& to = mesh.wallVertices[index * 4 + 1];
        auto [nearest, furthest] = std::minmax(from.z, to.z);

        if (from.x != x || to.x != x || z < nearest || z > furthest)
            continue;

        auto range = HeightRange {};

        for (auto corner = 0; corner < 4; ++corner)
        {
            auto y = mesh.wallVertices[index * 4 + corner].y;
            range.bottom = std::min(range.bottom, y);
            range.top = std::max(range.top, y);
        }

        ranges.add(range);
    }

    return ranges;
}

auto tFlushTower = test("BuildingMesh/flushWallsOfStackedPartsOverlap") = []
{
    auto building = boxBuilding();
    auto flushTower =
        World::Ring {{-10.f, -5.f}, {-10.f, 5.f}, {2.f, 5.f}, {2.f, -5.f}};
    building.roofSurvey = eacp::Vector<World::RoofSection> {
        {12.f, 0.f, building.outline, {}}, {40.f, 12.f, flushTower, {}}};

    auto walls = wallsCrossing(meshOf(building, terrainOf(flat)), -10.f, 0.f);

    check(walls.size() == 2);
    check(walls[1].bottom < walls[0].top - 0.01f);
    check(walls[1].top > walls[0].top);
};

auto tSetbacks = test("BuildingMesh/inferredSetbacksAreClosedSolids") = []
{
    constexpr auto curtainWall = 7;

    auto building = boxBuilding(20.f);
    building.height = 104.f;
    building.groundStoreyHeight = 4.f;
    building.floors = 41;
    building.type = curtainWall;

    auto mesh = meshOf(building, terrainOf(flat));
    auto towerFloor = flatGround + 21.45;

    check(mesh.numParts == 2);
    check(mesh.walls.size() == 8);
    check(mesh.roofIndices.size() == 12);
    check(everyTriangleFacesItsNormal(mesh));
    check(isClosedAbove(mesh, 1, towerFloor));
    check(isNear(signedVolume(mesh, 0, flatGround - 0.35), 1600.0 * 21.85, 0.1));
    check(isNear(signedVolume(mesh, 1, towerFloor), 28.8 * 28.8 * 82.55, 0.1));
};

auto tSlope = test("BuildingMesh/wallsReachBelowSlopingGround") = []
{
    auto mesh = meshOf(boxBuilding(), terrainOf(risingEastwards));

    auto belowDownhillKerb = 3.978 - 0.29;
    auto belowDownhillCorner = 4.0 - 0.27;
    auto belowBase = flatGround - 0.35;

    check(mesh.walls.size() == 4);
    check(isNear(mesh.walls[0].bottom, belowDownhillKerb));
    check(isNear(mesh.walls[1].bottom, belowDownhillCorner));
    check(isNear(mesh.walls[2].bottom, belowBase));
    check(isNear(mesh.walls[3].bottom, belowDownhillCorner));
    check(everyTriangleFacesItsNormal(mesh));
};

float pitEightMetresBeforeTheEnd(World::PointXZ point)
{
    return point == World::PointXZ {-12.f, 4.f} ? 2.f : flatGround;
}

float pitFourMetresBeforeTheEnd(World::PointXZ point)
{
    return point == World::PointXZ {-12.f, 8.f} ? 2.f : flatGround;
}

auto tLongWall = test("BuildingMesh/longWallsReadTheGroundEveryEightMetres") = []
{
    auto building = boxBuilding(12.f);
    auto sampled = meshOf(building, terrainOf(pitEightMetresBeforeTheEnd));
    auto missed = meshOf(building, terrainOf(pitFourMetresBeforeTheEnd));

    check(isNear(sampled.walls[0].bottom, 2.0 - 0.27));
    check(isNear(missed.walls[0].bottom, flatGround - 0.35));
};

auto tShortEdges =
    test("BuildingMesh/edgesUnderTwoAndAHalfCentimetresAreSkipped") = []
{
    auto building = boxBuilding();
    building.outline = {{-10.f, -10.f},
                        {-10.f, -9.98f},
                        {-10.f, 10.f},
                        {-9.97f, 10.f},
                        {10.f, 10.f},
                        {10.f, -10.f}};

    auto mesh = meshOf(building, terrainOf(flat));

    check(mesh.walls.size() == 5);
    check(mesh.walls[0].edge == 1);
    check(mesh.walls[1].edge == 2);
    check(isNear(mesh.walls[1].width, 0.03));
};

auto tSecondBuilding = test("BuildingMesh/buildingsShareOneMesh") = []
{
    auto terrain = terrainOf(flat);
    auto prisms = Shapes::prismsOf(boxBuilding(), terrain);
    auto mesh = Shapes::BuildingMesh {};
    addBuilding(mesh, prisms, terrain);
    addBuilding(mesh, prisms, terrain);

    check(mesh.numParts == 2);
    check(mesh.walls.size() == 8);
    check(mesh.walls[4].part == 1);
    check(mesh.wallVertices[16].wall == 4);
    check(mesh.wallIndices[24] == 16);
    check(mesh.roofVertices[4].part == 1);
    check(everyTriangleFacesItsNormal(mesh));
    check(isNear(signedVolume(mesh, 1, flatGround - 0.35), 8140.0, 0.05));
};

struct BuildingSolid
{
    BuildingSolid(const World::Building& building, const World::Terrain& terrain)
        : prisms(Shapes::prismsOf(building, terrain))
        , origin(building.outline[0])
        , roofAreas(prisms.size())
        , wallAreas(prisms.size())
    {
        addBuilding(mesh, prisms, terrain);

        for (auto& triangle: trianglesOf(mesh))
            if (triangle.isRoof)
                roofAreas[triangle.part] += triangle.scaledNormal().y * 0.5;

        for (auto index = 0; index < mesh.walls.size(); ++index)
        {
            auto& wall = mesh.walls[index];
            auto& corner = mesh.wallVertices[index * 4];
            auto outwards = ((double) corner.x - origin.x) * corner.normalX
                            + ((double) corner.z - origin.z) * corner.normalZ;
            wallAreas[wall.part] += outwards * wall.width * 0.5;
        }
    }

    double volume() const
    {
        auto total = 0.0;

        for (auto part = 0; part < prisms.size(); ++part)
            total += roofAreas[part] * (prisms[part].top - prisms[part].bottom);

        return total;
    }

    Shapes::BuildingMesh mesh;
    eacp::Vector<Shapes::Prism> prisms;
    World::PointXZ origin;

    // By prism: the ground it covers, going by its roof and by its walls.
    eacp::Vector<double> roofAreas;
    eacp::Vector<double> wallAreas;
};

auto tWholeCity = test("BuildingMesh/everyBuildingInTheCityIsSolid") = []
{
    auto terrain = World::Terrain::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();
    auto numWithoutVolume = 0;
    auto numWrongTriangles = 0;
    auto numUnevenParts = 0;
    auto numUpsideDownWalls = 0;
    auto numWalls = 0;
    auto numTriangles = 0;

    for (auto& tile: tiles)
        for (auto& building: tile.buildings)
        {
            auto solid = BuildingSolid {building, terrain};
            auto triangles = trianglesOf(solid.mesh);

            numWalls += solid.mesh.walls.size();
            numTriangles += triangles.size();
            numWithoutVolume += solid.volume() > 0.0 ? 0 : 1;

            for (auto& triangle: triangles)
                numWrongTriangles += facesItsNormal(triangle) ? 0 : 1;

            for (auto& wall: solid.mesh.walls)
                numUpsideDownWalls += wall.top > wall.bottom ? 0 : 1;

            for (auto part = 0; part < solid.prisms.size(); ++part)
            {
                auto walls = solid.wallAreas[part];
                auto tolerance = 0.05 + walls * 0.001;
                numUnevenParts +=
                    isNear(solid.roofAreas[part], walls, tolerance) ? 0 : 1;
            }
        }

    check(numWalls == 836852);
    check(numTriangles == 2321066);
    check(numWithoutVolume == 0);
    check(numWrongTriangles == 0);
    check(numUnevenParts == 0);
    check(numUpsideDownWalls == 0);
};
} // namespace BuildingMeshTests
