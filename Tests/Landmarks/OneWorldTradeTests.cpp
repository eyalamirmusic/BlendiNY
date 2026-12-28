#include <blendiny/Landmarks/LandmarkShape.h>
#include <blendiny/Landmarks/Landmarks.h>

#include <eacp/Core/Maths/Vec.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace OneWorldTradeTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;

constexpr auto oneWorldTrade = 1088469;
constexpr auto shaftTier = 1;
constexpr auto numShaftWalls = 8;
constexpr auto firstFlashing = 2;
constexpr auto numFlashings = 4;
constexpr auto baseTop = 56.6928f;
constexpr auto shaftTop = 416.9664f;

bool isNear(float a, float b, float tolerance = 0.01f)
{
    return std::abs(a - b) < tolerance;
}

struct Triangle
{
    Vec3 normal() const
    {
        return eacp::Maths::normalize(
            cross(corners[1] - corners[0], corners[2] - corners[0]));
    }

    std::array<Vec3, 3> corners;
};

template <typename Vertex>
Vec3 positionOf(const Vertex& vertex)
{
    return {vertex.x, vertex.y, vertex.z};
}

template <typename Vertex>
Triangle triangleAt(const eacp::Vector<Vertex>& vertices,
                    const eacp::Vector<std::uint32_t>& indices,
                    int first)
{
    auto corner = [&](int index)
    { return positionOf(vertices[(int) indices[first + index]]); };

    return {{corner(0), corner(1), corner(2)}};
}

struct Tower
{
    Tower() { shape.addTo(mesh, records, 0); }

    eacp::Vector<Triangle> wallsOf(int tier) const
    {
        auto triangles = eacp::Vector<Triangle> {};

        for (auto first = 0; first < mesh.wallIndices.size(); first += 3)
        {
            auto wall = mesh.wallVertices[(int) mesh.wallIndices[first]].wall;

            if ((int) mesh.walls[(int) wall].part == tier)
                triangles.add(
                    triangleAt(mesh.wallVertices, mesh.wallIndices, first));
        }

        return triangles;
    }

    eacp::Vector<Triangle> roofOf(int tier) const
    {
        auto triangles = eacp::Vector<Triangle> {};

        for (auto first = 0; first < mesh.roofIndices.size(); first += 3)
            if ((int) mesh.roofVertices[(int) mesh.roofIndices[first]].part == tier)
                triangles.add(
                    triangleAt(mesh.roofVertices, mesh.roofIndices, first));

        return triangles;
    }

    int firstWallOf(int tier) const
    {
        auto found =
            std::ranges::find(mesh.walls, (std::uint32_t) tier, &Shapes::Wall::part);
        return (int) (found - mesh.walls.begin());
    }

    const Landmarks::Landmark& landmark = *Landmarks::findLandmark(oneWorldTrade);
    World::Terrain terrain = World::Terrain::embedded();
    Landmarks::LandmarkShape shape {landmark, terrain};
    Shapes::BuildingMesh mesh;
    eacp::Vector<Shapes::WallRecord> records;
    float base = terrain.heightAt(landmark.frame.centre);
};

auto tClosed = test("OneWorldTrade/baseShaftAndRoofMeetWithoutAGap") = []
{
    using Position = std::array<float, 3>;
    auto tower = Tower {};
    auto edges = std::map<std::pair<Position, Position>, int> {};
    auto triangles = tower.wallsOf(0);

    for (auto& triangle: tower.wallsOf(shaftTier))
        triangles.add(triangle);

    for (auto& triangle: tower.roofOf(shaftTier))
        triangles.add(triangle);

    for (auto& [corners]: triangles)
        for (auto index = 0; index < 3; ++index)
        {
            auto& a = corners[(std::size_t) index];
            auto& b = corners[(std::size_t) (index + 1) % 3];
            auto from = Position {a.x, a.y, a.z};
            auto to = Position {b.x, b.y, b.z};
            ++edges[{from, to}];
            --edges[{to, from}];
        }

    // The base's walls reach into the ground, each to its own depth.
    auto shaftBottom = tower.shape.prisms[shaftTier].bottom;
    auto numAbove = 0;
    auto numOpen = 0;

    for (auto& [edge, count]: edges)
    {
        if (edge.first[1] < shaftBottom || edge.second[1] < shaftBottom)
            continue;

        ++numAbove;
        numOpen += count != 0;
    }

    check(numAbove > 2 * 16);
    check(numOpen == 0);
};

auto tOutwards = test("OneWorldTrade/eightTrianglesFaceOutwards") = []
{
    auto tower = Tower {};
    auto walls = tower.wallsOf(shaftTier);
    auto firstVertex = tower.firstWallOf(shaftTier) * 4;
    auto [centreX, centreZ] = tower.landmark.frame.centre;
    check(walls.size() == numShaftWalls);

    for (auto index = 0; index < walls.size(); ++index)
    {
        auto& triangle = walls[index];
        auto& [a, b, c] = triangle.corners;
        auto middle = (a + b + c) * (1.f / 3.f);
        auto normal = triangle.normal();
        auto outwards = eacp::Maths::normalize(
            Vec3 {middle.x - centreX, 0.f, middle.z - centreZ});
        check(dot(normal, outwards) > 0.99f);

        // Those that stand on the base lean out by 1.33 m and the others lean in
        // by 21 m.
        auto isStanding = index % 2 == 0;
        auto slope = (isStanding ? -1.33f : 21.f) / (shaftTop - baseTop);
        check(isNear(normal.y, slope, 0.001f));

        for (auto corner = 0; corner < 4; ++corner)
        {
            auto& vertex = tower.mesh.wallVertices[firstVertex + index * 4 + corner];
            auto drawn = Vec3 {vertex.normalX, vertex.normalY, vertex.normalZ};
            check(dot(drawn, normal) > 0.9999f);
        }
    }
};

auto tLevel = test("OneWorldTrade/floorsStayLevelAcrossTheEdges") = []
{
    auto tower = Tower {};
    auto first = tower.firstWallOf(shaftTier);
    auto& expected = tower.records[first];
    check(isNear(expected.floorY, tower.base + baseTop));
    check(isNear(expected.floorY + expected.rise, tower.base + shaftTop));
    check(isNear(expected.rise / (float) (expected.floors - 1), 4.05f, 0.02f));

    for (auto wall = first; wall < first + numShaftWalls; ++wall)
    {
        auto& record = tower.records[wall];
        check(record.floorY == expected.floorY);
        check(record.rise == expected.rise);
        check(record.floors == expected.floors);
        check(record.firstStorey == 0.f);

        auto isStanding = (wall - first) % 2 == 0;
        check(isNear(record.width, isStanding ? 62.f : 45.72f));

        // The columns of windows stand upright, on both sides of the middle.
        for (auto corner = 0; corner < 4; ++corner)
        {
            auto& vertex = tower.mesh.wallVertices[wall * 4 + corner];
            auto isLow = vertex.y == record.floorY;
            auto along = isLow == isStanding
                             ? (corner == 0 || corner == 3 ? 0.f : record.width)
                             : record.width * 0.5f;
            check(isNear(vertex.along, along));
        }
    }
};

auto tLooks = test("OneWorldTrade/allTrianglesShareTheTowersOwnGlass") = []
{
    constexpr auto itsOwnGlass = 8;

    auto tower = Tower {};
    auto first = tower.firstWallOf(shaftTier);

    for (auto index = 0; index < numShaftWalls; ++index)
    {
        auto look = (int) tower.records[first + index].building;
        check(tower.shape.looks[look].walls.finish == itsOwnGlass);
    }

    check(tower.shape.looks.size() == tower.landmark.tiers.size());
};

auto tFlashings = test("OneWorldTrade/flashingsStandJustOutOfTheGlass") = []
{
    auto tower = Tower {};
    auto glass = tower.wallsOf(shaftTier);

    for (auto tier = firstFlashing; tier < firstFlashing + numFlashings; ++tier)
        for (auto& [corners]: tower.wallsOf(tier))
        {
            auto middle = (corners[0] + corners[1] + corners[2]) * (1.f / 3.f);
            auto furthestOut = -100.f;

            for (auto& face: glass)
                furthestOut = std::max(furthestOut,
                                       dot(face.normal(), middle - face.corners[0]));

            check(furthestOut > 0.04f && furthestOut < 0.25f);
        }
};
} // namespace OneWorldTradeTests
