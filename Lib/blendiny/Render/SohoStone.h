#pragma once

#include "GroundCover.h"
#include "GroundFinish.h"
#include "GroundScans.h"

#include <array>
#include <span>

namespace blendiny::Render
{
// A straight road through SoHo, in world metres.
struct SohoRoad
{
    float centre = 0.f;
    float halfWidth = 0.f;
};

// By x, the roads that run along z.
constexpr auto sohoNorthSouthRoads = std::array {SohoRoad {-150.f, 8.86f},
                                                 SohoRoad {-75.f, 4.36f},
                                                 SohoRoad {0.f, 4.36f},
                                                 SohoRoad {75.f, 4.36f},
                                                 SohoRoad {160.f, 8.86f}};

// By z, the roads that run along x.
constexpr auto sohoEastWestRoads = std::array {SohoRoad {-315.f, 5.7f},
                                               SohoRoad {-154.f, 5.7f},
                                               SohoRoad {10.f, 6.7f},
                                               SohoRoad {135.f, 5.7f}};

// sRGB. The tints of one kind of stone, for one of the four covers of slabs.
std::span<const std::uint32_t> sohoTintsOf(GroundCover stone);

// The average of all granites, for GroundCover::SohoStone.
constexpr auto sohoStoneTint = 0xede7dfu;

// A level rectangle in world metres, up to the middle of the joints around it.
struct SohoSlabShape
{
    // At its lowest x and z, and at its highest.
    Vec3 northWest;
    Vec3 southEast;

    GroundCover stone = GroundCover::SohoGranite;

    // An index into sohoTintsOf().
    int tint = 0;
};

// Its vertices carry their corner of the slab in place of a normal.
void addSohoSlab(Mesh& mesh, const SohoSlabShape& slab);

// The upright side of a slab, in world metres and along the world's x or z.
struct SohoKerbFaceShape
{
    // The ends of the slab's edge, as seen from the road.
    Vec3 topLeft;
    Vec3 topRight;

    float height = 0.f;

    // The slab's own.
    GroundCover stone = GroundCover::SohoKerbStone;
    int tint = 0;
};

// Its vertices carry which way it faces and their end of it in place of a normal.
void addSohoKerbFace(Mesh& mesh, const SohoKerbFaceShape& face);

// For the vertex stage, from MeshVertex::normal of a kerb face.
eacp::GPU::Float3 kerbFaceNormal(const eacp::GPU::Float2& packedNormal);

// For the vertex stage, from MeshVertex::normal: from -1 to 1 across a slab along the
// world's x and z, and 0 across the thickness of a kerb face. Means nothing for other
// covers.
eacp::GPU::Float2 placeOnSlab(const eacp::GPU::Float2& packedNormal,
                              const eacp::GPU::Bool& isKerbFace);

// The part of a slab that a pixel shows. Make the steps outside any branch.
struct SlabPart
{
    // One of the covers of SoHo's stone, or SohoKerbFace.
    eacp::GPU::Float code;

    // From placeOnSlab(), and how far it moves from one pixel to the next.
    eacp::GPU::Float2 place;
    eacp::GPU::Float2 stepRight;
    eacp::GPU::Float2 stepDown;
};

// All covers of SoHo's stone, for the fragment stage. `ground` has their tint as its
// albedo. `place` is along the world's x and z, not on the street grid, and has kerb
// faces folded out into the ground's plane.
GroundFinish sohoStoneOver(const GroundFinish& ground,
                           const eacp::GPU::Texture2D& noise,
                           const GroundScans& scans,
                           const ScannedPlace& place,
                           const SlabPart& slab);
} // namespace blendiny::Render
