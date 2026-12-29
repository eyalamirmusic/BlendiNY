#pragma once

#include <blendiny/World/Terrain.h>
#include <blendiny/World/Tile.h>

#include <cstdint>

namespace blendiny::Shapes
{
// The surface code every kerb face carries, whichever surface it drops from.
constexpr auto kerbSurface = 11;

// Metres from a kerb's top to the bottom of its face, anywhere but at the shore.
constexpr auto kerbDrop = 0.245f;

struct GroundVertex
{
    // World metres.
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    float normalX = 0.f;
    float normalY = 1.f;
    float normalZ = 0.f;

    // GroundLayer::surface, or kerbSurface.
    int surface = 0;

    // Those of GroundLayer, but never on a kerb face.
    bool isCobbled = false;
    bool isSohoStone = false;
};

// A straight stretch of a kerb's top, by the vertices at its ends. Its surface is on
// the right going from one to the other, as seen from above.
struct KerbEdge
{
    std::uint32_t from = 0;
    std::uint32_t to = 0;

    // Those of the GroundLayer that ends here.
    int surface = 0;
    bool isSohoStone = false;
};

struct GroundMesh
{
    eacp::Vector<GroundVertex> vertices;
    eacp::Vector<std::uint32_t> indices;
    eacp::Vector<KerbEdge> kerbs;
};

// Metres above the terrain, for a GroundLayer::surface.
float groundLevelOf(int surface);

// The tile's surfaces draped over the terrain, with their kerbs. Triangles wind
// counter-clockwise seen from the side their normals point to.
GroundMesh groundMeshOf(const World::Tile& tile, const World::Terrain& terrain);
} // namespace blendiny::Shapes
