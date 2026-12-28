#pragma once

#include <EACPModels/Maths/Bounds.h>

#include <eacp/GPU/Codegen/PackedVertex.h>
#include <eacp/Graphics/Primitives/Primitives.h>

#include <cstdint>

namespace blendiny::Render
{
using eacp::Graphics::Color;
using eacp::Maths::Vec3;
using EACPModels::Bounds;

struct MeshVertex
{
    // World metres.
    Vec3 position;

    // Octahedral: packedNormal() and unpackedNormal().
    eacp::GPU::SNorm16x2 normal;

    // sRGB; the alpha is a GroundCover, None when opaque.
    eacp::GPU::UNorm8x4 colour;
};

// Touches no GPU, so it can be built on any thread.
struct Mesh
{
    // `normal` must be unit length. Returns the vertex's index.
    std::uint32_t
        addVertex(const Vec3& position, const Vec3& normal, const Color& srgb);

    // Counter-clockwise seen from outside.
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c);

    eacp::Vector<MeshVertex> vertices;
    eacp::Vector<std::uint32_t> indices;

    // Kept by addVertex(); fill it in when writing `vertices` directly.
    Bounds bounds;
};

eacp::GPU::SNorm16x2 packedNormal(const Vec3& unitNormal);
Vec3 unpackedNormal(const eacp::GPU::SNorm16x2& packed);
} // namespace blendiny::Render
