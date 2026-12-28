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

    // A play tower is one frame and one deck on the same foot. The frame is the posts,
    // their roof and the railing at minus x. Its tint is that of the roof and railing.
    PlayFrame,
    RoofedPlayFrame,
    LowPlayFrame,

    // With a ladder at minus z, and a slide towards plus z.
    PlayDeck,
    LowPlayDeck,

    // Without a slide. It goes on a PlayFrame turned by half a circle, and brings
    // that frame's roof in its own tint.
    SecondPlayDeck,

    // Along x, between the decks of two towers. Its foot is on the ground below.
    PlayBridge,

    // Its tint is that of the wood.
    ParkBench,

    // Two swings that hang from a bar along x.
    Swings,

    // Half of a climbing frame: a wall with holds that leans on another, turned by
    // half a circle around the same foot. Its lower edge is towards plus z.
    ClimbingWall,

    // The half that is turned: its mirrored holds end up at the same x as the other's.
    BackClimbingWall,

    // The bars are along x, and the way under them along z.
    MonkeyBars
};

inline constexpr auto numStreetObjectShapes = 33;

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

// The same to its four posts, along x and along z.
inline constexpr auto playPostsReach = 0.713f;

// Metres, of the walkway between two play towers.
inline constexpr auto playBridgeLength = 2.417f;
inline constexpr auto playBridgeWidth = 0.928f;

// Metres, from the middle of a pair of swings to its four feet, and to the middle of
// each seat.
inline constexpr auto swingFeetAlongX = 1.37f;
inline constexpr auto swingFeetAlongZ = 1.052f;
inline constexpr auto swingSeatAlongX = 0.627f;
inline constexpr auto swingSeatWidth = 0.459f;

// Metres, from the ridge of a climbing frame to the feet of its walls, and from the
// middle of the monkey bars to their four posts.
inline constexpr auto climbingFeetAlongX = 1.19f;
inline constexpr auto climbingFeetAlongZ = 1.457f;
inline constexpr auto monkeyPostsAlongX = 0.761f;
inline constexpr auto monkeyPostsAlongZ = 1.433f;
inline constexpr auto monkeyPostRadius = 0.063f;

// sRGB, of playground equipment.
inline constexpr auto playPaints =
    std::array {0xcb5a34u, 0x157797u, 0x357e63u, 0xd09933u};

// Touches no GPU.
StreetObjectShapes makeStreetObjectShapes();
} // namespace blendiny::Render
