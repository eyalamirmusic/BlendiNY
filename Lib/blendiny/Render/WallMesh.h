#pragma once

#include "Mesh.h"

#include <cstdint>

namespace blendiny::Render
{
// Into WallMesh::walls.
struct WallIndex
{
    using ShaderValue = eacp::GPU::UInt;
    static constexpr auto vertexFormat = eacp::GPU::VertexFormat::UInt;

    constexpr operator std::uint32_t() const { return value; }

    std::uint32_t value = 0;
};

struct WallVertex
{
    // World metres.
    Vec3 position;

    // Metres from the first point of the wall's edge.
    float along = 0.f;

    // Octahedral: packedNormal() and unpackedNormal().
    eacp::GPU::SNorm16x2 normal;

    WallIndex wall;
};

static_assert(sizeof(WallVertex) == 24);

// One wall as the shader reads it. Lengths are in metres.
struct WallRecord
{
    // Into WallMesh::buildings.
    std::uint32_t building = 0;

    float width = 0.f;

    // Where the first storey starts, above sea level.
    float floorY = 0.f;

    // From floorY to the top of the wall.
    float rise = 0.f;

    // The height of the ground storey, or 0 without one.
    float firstStorey = 0.f;

    // Counts the ground storey. Where there is none, one more than the storeys.
    std::uint8_t floors = 1;

    // 0 for a party wall, 1 for an open side and 2 for a street front.
    std::uint8_t frontage = 0;
    std::uint16_t spare = 0;

    std::uint16_t startColumn = 0;
    std::int16_t startFloor = 0;

    // The number of windows in the one vertical strip at the wall's middle, or 0
    // where windows are spread evenly. At most 255; the ground storey has no strip.
    std::uint32_t elevation = 0;
};

static_assert(sizeof(WallRecord) == 32);

// The colours and window frames of vertical strips of windows.
enum class StripStyle : std::uint8_t
{
    // The Empire State Building's.
    redFrames,

    // The Chrysler Building's shaft, its setbacks and its podium.
    ribbedSpandrels,
    darkSpandrels,
    marbleSpandrels
};

// What the walls of one building have in common, as the shader reads it.
struct BuildingRecord
{
    std::uint32_t seed = 0;

    // 0 to 9.
    std::uint8_t type = 0;

    std::uint8_t tint = 0;
    std::uint8_t finish = 0;

    // Of the walls with an `elevation`.
    StripStyle strips = StripStyle::redFrames;

    // A row of the table of exposed party walls, counted from 1, or 0 for none.
    std::uint32_t exposure = 0;

    // sRGB; alpha is unused.
    eacp::GPU::UNorm8x4 colour;
};

static_assert(sizeof(BuildingRecord) == 16);

// Touches no GPU, so it can be built on any thread.
struct WallMesh
{
    eacp::Vector<WallVertex> vertices;

    // Triangles are counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;

    eacp::Vector<WallRecord> walls;
    eacp::Vector<BuildingRecord> buildings;

    // Of the vertices.
    Bounds bounds;
};
} // namespace blendiny::Render
