#include "BuildingMesh.h"

#include "Rings.h"
#include "Triangulate.h"

#include <eacp/Core/Maths/Vec.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Shapes
{
namespace
{
constexpr auto shortestWall = 0.025f;

constexpr auto depthBelowBase = 0.35f;
constexpr auto depthBelowGround = 0.27f;
constexpr auto groundSampleSpacing = 8.f;
constexpr auto depthBelowKerb = 0.29f;

// Walls of stacked parts share no corners, so meeting edge to edge they would
// leave cracks between them.
constexpr auto depthBelowLowerRoof = 0.05f;

struct Edge
{
    Edge(World::PointXZ fromToUse, World::PointXZ toToUse)
        : from(fromToUse)
        , to(toToUse)
        , width(std::hypot(to.x - from.x, to.z - from.z))
    {
    }

    World::PointXZ pointAt(float along) const
    {
        auto proportion = along / width;

        return {from.x + (to.x - from.x) * proportion,
                from.z + (to.z - from.z) * proportion};
    }

    World::PointXZ normal() const
    {
        return {(from.z - to.z) / width, (to.x - from.x) / width};
    }

    World::PointXZ from;
    World::PointXZ to;
    float width = 0.f;
};

float bottomOnGround(const Edge& edge, float base, const World::Terrain& terrain)
{
    auto lowestGround =
        std::min(terrain.heightAt(edge.from), terrain.heightAt(edge.to));

    for (auto along = groundSampleSpacing; along < edge.width;
         along += groundSampleSpacing)
        lowestGround = std::min(lowestGround, terrain.heightAt(edge.pointAt(along)));

    auto middle = edge.pointAt(edge.width * 0.5f);
    auto normal = edge.normal();
    auto kerb = terrain.heightAt(
        {middle.x + normal.x * kerbDistance, middle.z + normal.z * kerbDistance});

    return std::min({base - depthBelowBase,
                     lowestGround - depthBelowGround,
                     kerb - depthBelowKerb});
}

int surveyedEdge(int edge, int numEdges, Winding winding)
{
    if (winding == Winding::surveyed)
        return edge;

    return (2 * numEdges - 2 - edge) % numEdges;
}

struct PrismMesher
{
    void addWalls(const World::Ring& ring, int ringIndex, Winding winding)
    {
        for (auto index = 0; index < ring.size(); ++index)
        {
            auto edge = Edge {ring[index], ring[(index + 1) % ring.size()]};

            if (edge.width < shortestWall)
                continue;

            auto wall = Wall {};
            wall.part = mesh.numParts;
            wall.ring = ringIndex;
            wall.edge = surveyedEdge(index, ring.size(), winding);
            wall.width = edge.width;
            wall.bottom = prism.standsOnGround
                              ? bottomOnGround(edge, prism.bottom, terrain)
                              : prism.bottom - depthBelowLowerRoof;
            wall.top = prism.top;
            addQuad(edge, wall);
        }
    }

    void addQuad(const Edge& edge, const Wall& wall)
    {
        auto wallIndex = (std::uint32_t) mesh.walls.size();
        auto firstVertex = (std::uint32_t) mesh.wallVertices.size();
        auto normal = edge.normal();

        auto addCorner = [&](World::PointXZ point, float y, float along)
        {
            mesh.wallVertices.add(
                {point.x, y, point.z, normal.x, 0.f, normal.z, along, wallIndex});
        };

        addCorner(edge.from, wall.bottom, 0.f);
        addCorner(edge.to, wall.bottom, edge.width);
        addCorner(edge.to, wall.top, edge.width);
        addCorner(edge.from, wall.top, 0.f);

        for (auto corner: {0u, 1u, 2u, 0u, 2u, 3u})
            mesh.wallIndices.add(firstVertex + corner);

        mesh.walls.add(wall);
    }

    void addTriangles()
    {
        auto& lower = prism.outline;
        auto& upper = prism.topOutline;

        for (auto index = 0; index < lower.size(); ++index)
        {
            auto next = (index + 1) % lower.size();

            auto standing = Edge {lower[index], lower[next]};
            addTriangle(standing, prism.bottom, upper[index], prism.top, index * 2);

            auto hanging = Edge {upper[index], upper[next]};
            addTriangle(
                hanging, prism.top, lower[next], prism.bottom, index * 2 + 1);
        }
    }

    void addTriangle(
        const Edge& level, float levelY, World::PointXZ tip, float tipY, int index)
    {
        using eacp::Maths::Vec3;

        auto wallIndex = (std::uint32_t) mesh.walls.size();
        auto firstVertex = (std::uint32_t) mesh.wallVertices.size();
        auto stands = tipY > levelY;

        auto from = Vec3 {level.from.x, levelY, level.from.z};
        auto to = Vec3 {level.to.x, levelY, level.to.z};
        auto end = Vec3 {tip.x, tipY, tip.z};
        auto across = cross(to - from, end - from);
        auto normal = eacp::Maths::normalize(stands ? across : across * -1.f);
        auto tipAlong = dot(end - from, to - from) / level.width;

        auto addCorner = [&](const Vec3& point, float along)
        {
            mesh.wallVertices.add({point.x,
                                   point.y,
                                   point.z,
                                   normal.x,
                                   normal.y,
                                   normal.z,
                                   along,
                                   wallIndex});
        };

        auto addLevelSide = [&]
        {
            addCorner(stands ? from : to, stands ? 0.f : level.width);
            addCorner(stands ? to : from, stands ? level.width : 0.f);
        };

        auto addTipTwice = [&]
        {
            addCorner(end, tipAlong);
            addCorner(end, tipAlong);
        };

        if (stands)
        {
            addLevelSide();
            addTipTwice();
        }
        else
        {
            addTipTwice();
            addLevelSide();
        }

        for (auto corner: {0u, stands ? 1u : 2u, stands ? 2u : 3u})
            mesh.wallIndices.add(firstVertex + corner);

        auto wall = Wall {};
        wall.part = mesh.numParts;
        wall.edge = index;
        wall.width = level.width;
        wall.bottom = prism.bottom;
        wall.top = prism.top;
        mesh.walls.add(wall);
    }

    void addRoofPoints(const World::Ring& ring)
    {
        for (auto& point: ring)
            mesh.roofVertices.add(
                {point.x, prism.top, point.z, 0.f, 1.f, 0.f, mesh.numParts});
    }

    void addRoof()
    {
        auto firstVertex = (std::uint32_t) mesh.roofVertices.size();
        addRoofPoints(prism.outline);

        for (auto& hole: prism.holes)
            addRoofPoints(hole);

        for (auto index: triangulate(prism.outline, prism.holes))
            mesh.roofIndices.add(firstVertex + index);
    }

    void addTapered()
    {
        addTriangles();

        auto firstVertex = (std::uint32_t) mesh.roofVertices.size();
        addRoofPoints(prism.topOutline);

        for (auto index: triangulate(prism.topOutline, {}))
            mesh.roofIndices.add(firstVertex + index);

        ++mesh.numParts;
    }

    void add()
    {
        if (!prism.topOutline.empty())
        {
            addTapered();
            return;
        }

        addWalls(prism.outline, Wall::outlineRing, prism.outlineWinding);

        for (auto hole = 0; hole < prism.holes.size(); ++hole)
            addWalls(prism.holes[hole], hole, prism.holeWindings[hole]);

        addRoof();
        ++mesh.numParts;
    }

    BuildingMesh& mesh;
    const Prism& prism;
    const World::Terrain& terrain;
};
} // namespace

void addBuilding(BuildingMesh& mesh,
                 const eacp::Vector<Prism>& prisms,
                 const World::Terrain& terrain)
{
    for (auto& prism: prisms)
        PrismMesher {mesh, prism, terrain}.add();
}
} // namespace blendiny::Shapes
