#pragma once

#include "Mesh.h"
#include "RoadPaintSymbols.h"

#include <eacp/Core/Maths/Vec.h>

#include <array>

namespace blendiny::Render
{
// One painted rectangle.
struct RoadPaintStroke
{
    // World metres.
    Vec3 centre;

    // The x and z of its level direction, of unit length. Across it is (z, -x).
    eacp::Maths::Vec2 direction;

    // Metres.
    float length = 1.f;
    float width = 1.f;

    // sRGB. Alpha multiplies the colour in linear light.
    eacp::GPU::UNorm8x4 colour;

    // Read by a driver who looks along `direction`.
    RoadPaintSymbol symbol = RoadPaintSymbol::None;
};

struct RoadPaintCorner
{
    // Metres from the stroke's centre.
    float along = 0.f;
    float across = 0.f;

    // World metres.
    float height = 0.f;
};

// The farthest that a corner can be from its stroke's centre, in metres.
inline constexpr auto roadPaintReach = 40.f;
inline constexpr auto roadPaintRise = 32.f;

// The part of a stroke between four corners, drawn as one instance. Pieces of one
// stroke that share a corner place it at exactly the same point.
struct RoadPaintPiece
{
    Vec3 cornerAt(int corner) const;
    RoadPaintSymbol symbol() const;

    Vec3 strokeCentre;
    eacp::GPU::SNorm16x2 direction;

    // Length and width.
    eacp::GPU::Float16x2 strokeSize;

    // sRGB, then the RoadPaintSymbol as a whole byte.
    eacp::GPU::UNorm8x4 colourAndSymbol;

    // Octahedral: packedNormal() and unpackedNormal().
    eacp::GPU::SNorm16x2 normal;

    // Of the four corners, in units of roadPaintReach.
    eacp::GPU::SNorm16x4 along;

    // From 0 to 1 over the stroke's width.
    eacp::GPU::UNorm8x4 across;

    // Above the stroke's centre, in units of roadPaintRise.
    eacp::GPU::SNorm16x4 rise;
};

static_assert(sizeof(RoadPaintPiece) == 48);

// Flat strokes that lie on the ground. Touches no GPU, so it can be built on any
// thread.
struct RoadPaintMesh
{
    // The corners are counter-clockwise seen from above; a triangle repeats its
    // last one. `normal` must be unit length.
    void add(const RoadPaintStroke& stroke,
             const Vec3& normal,
             const std::array<RoadPaintCorner, 4>& corners);

    // Later pieces cover earlier ones.
    eacp::Vector<RoadPaintPiece> pieces;

    // Of the corners.
    Bounds bounds;
};
} // namespace blendiny::Render
