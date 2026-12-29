#pragma once

#include "GroundMesh.h"

namespace blendiny::Shapes
{
// Metres.
constexpr auto kerbTopWidth = 0.164f;
constexpr auto gutterWidth = 0.417f;

enum class KerbStrip
{
    // By the axis of the street grid that the kerb runs closer to.
    TopAlongX,
    TopAlongZ,

    Gutter
};

struct KerbStripVertex
{
    // World metres.
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    float normalX = 0.f;
    float normalY = 1.f;
    float normalZ = 0.f;

    KerbStrip strip = KerbStrip::Gutter;
    float metresFromKerb = 0.f;
};

struct KerbStrips
{
    eacp::Vector<KerbStripVertex> vertices;
    eacp::Vector<std::uint32_t> indices;
};

// The granite along every sidewalk's edge with the road, but not SoHo's, whose
// sohoSlabs() include kerb stones. Beside it the gutter, which cobbled roads do without.
// They lie exactly on the tile's `ground`, so they need a lift in depth. Triangles face
// up.
KerbStrips kerbStripsOf(const GroundMesh& ground,
                        const World::Tile& tile,
                        const World::Terrain& terrain);
} // namespace blendiny::Shapes
