#pragma once

#include "Mesh.h"

#include <array>

namespace blendiny::Render
{
// Another kind of street object joins with a value here and its case in
// makeStreetObjectShapes().
enum class StreetObjectShape
{
    Hydrant,
    RingRack,
    HoopRack,
    Lamp,
    TallLamp,
    CurvedLamp,
    WireBin,
    LinedBin,
    BlueRecyclingBin,
    GreenRecyclingBin,
    CompactorBin,
    DarkRibbedBin,
    GreenRibbedBin,
    BacklessBench,
    BenchWithBack,
    PhoneKiosk,
    BusShelter,
    SubwayStairs,
    Newsstand,
    SubwayElevator,

    // Its foot is that of the pole, and the basket hangs towards plus z.
    BasketballHoop,

    // With a slide towards plus z.
    PlayTower
};

inline constexpr auto numStreetObjectShapes = 22;

// In the object's own space: metres, with the pavement at y 0.
struct StreetObjectVertex
{
    Vec3 position;

    // Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;

    // sRGB. With an alpha of 1 the object's tint replaces it.
    eacp::GPU::UNorm8x4 colour;
};

static_assert(sizeof(StreetObjectVertex) == 20);

// Where one shape is within the shared indices.
struct StreetObjectPart
{
    // Metres: the side of a square as large as the shape seen from its widest side.
    float size() const;

    // Where the shape has dissolved completely, in metres from the eye.
    float fadeEnd() const;

    // Metres. A shadow map with larger texels than this cannot show its shadow.
    float largestShadowTexel() const;

    int firstIndex = 0;
    int indexCount = 0;
    Bounds bounds;
};

struct StreetObjectShapes
{
    const StreetObjectPart& operator[](StreetObjectShape shape) const
    {
        return parts[(std::size_t) shape];
    }

    eacp::Vector<StreetObjectVertex> vertices;

    // Counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;

    // By StreetObjectShape.
    std::array<StreetObjectPart, numStreetObjectShapes> parts;
};

// Metres, from the foot of a lamp along its own z axis to the middle of its light.
inline constexpr auto lampArmReach = 2.915f;

// The same to the middle of a basketball hoop's basket.
inline constexpr auto hoopReach = 1.9f;

// Metres, from the middle of a play tower to the end of its slide.
inline constexpr auto slideEnd = 4.55f;

// Touches no GPU.
StreetObjectShapes makeStreetObjectShapes();
} // namespace blendiny::Render
