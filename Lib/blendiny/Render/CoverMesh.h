#pragma once

#include "CoverPlates.h"
#include "Mesh.h"

#include <span>

namespace blendiny::Render
{
// A level, round iron cover on the ground, in world metres.
struct CoverShape
{
    Vec3 middle;
    CoverPlate plate = CoverPlate::Sewer;

    // Of the iron.
    float radius = 0.f;

    // Radians about Y.
    float turn = 0.f;

    // At least 3, all beyond the iron: how far the dark cut around it reaches, evenly
    // spaced and counter-clockwise from +x seen from above, before the turn. The iron
    // has as many corners.
    std::span<const float> cutRadii;
};

struct CoverVertex
{
    // World metres.
    Vec3 position;

    // Where in the atlas of CoverPlates, and 1 on the iron or 0 in the cut.
    Vec3 onAtlasAndIron;
};

// Touches no GPU, so it can be built on any thread.
struct CoverMesh
{
    void add(const CoverShape& cover);

    eacp::Vector<CoverVertex> vertices;

    // Counter-clockwise seen from above.
    eacp::Vector<std::uint32_t> indices;

    // Of the vertices.
    Bounds bounds;
};
} // namespace blendiny::Render
