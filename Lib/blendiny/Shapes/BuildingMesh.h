#pragma once

#include "BuildingPrisms.h"

#include <cstdint>

namespace blendiny::Shapes
{
struct WallVertex
{
    // World metres.
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    float normalX = 0.f;
    float normalY = 0.f;
    float normalZ = 0.f;

    // Metres from the first point of the wall's edge.
    float along = 0.f;

    // Into BuildingMesh::walls.
    std::uint32_t wall = 0;
};

struct RoofVertex
{
    // World metres.
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    float normalX = 0.f;
    float normalY = 1.f;
    float normalZ = 0.f;

    // Counted like Wall::part.
    std::uint32_t part = 0;
};

struct Wall
{
    static constexpr auto outlineRing = -1;

    // Counts the prisms added to the mesh, from 0.
    std::uint32_t part = 0;

    // outlineRing, or an index into the prism's holes.
    int ring = outlineRing;

    // Counted along the ring as surveyed, before any rewinding: on the main
    // prism's outline it is an index into World::Building::edgeStreets. Counts the
    // triangles instead where the prism has a topOutline.
    int edge = 0;

    // A triangle's is that of its level side.
    float width = 0.f;

    // Metres above sea level. The bottom is a little below the ground or the roof
    // that the wall stands on.
    float bottom = 0.f;
    float top = 0.f;
};

// Triangles are counter-clockwise seen from outside. There are no undersides.
struct BuildingMesh
{
    // Four per wall, in the order of `walls`: both bottom corners along the
    // edge, then the top ones back. A triangle has its single corner twice.
    eacp::Vector<WallVertex> wallVertices;
    eacp::Vector<std::uint32_t> wallIndices;

    eacp::Vector<RoofVertex> roofVertices;
    eacp::Vector<std::uint32_t> roofIndices;

    // Follows the prisms, and each prism's outline and holes edge by edge.
    // Edges too short to draw are left out.
    eacp::Vector<Wall> walls;

    std::uint32_t numParts = 0;
};

// Adds one building's walls and roofs to those already in the mesh.
void addBuilding(BuildingMesh& mesh,
                 const eacp::Vector<Prism>& prisms,
                 const World::Terrain& terrain);
} // namespace blendiny::Shapes
