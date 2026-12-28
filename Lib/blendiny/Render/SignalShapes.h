#pragma once

#include "Mesh.h"
#include "SignalInstance.h"

namespace blendiny::Render
{
// What a vertex moves with. SignalShader knows where each stands.
enum class SignalMount : std::uint8_t
{
    Pole,

    // From the pole at x 0 to the head at x MastArm::length, below the pole's top.
    MastArm,

    // From the pole at x 0 to the head at x 1.
    Bracket,

    // Around the head's middle line, at its height on a bracket.
    Head
};

enum class SignalFinish : std::uint8_t
{
    Own,

    // Takes the pole's SignalSteel instead.
    Steel
};

inline constexpr auto noSignalLamp = std::uint8_t {0};

constexpr std::uint8_t signalLampOf(Traffic::SignalLight light)
{
    return (std::uint8_t) (1 + (int) light);
}

// Metres. A mast arm and what hangs from it stand higher, on a longer pole.
inline constexpr auto shortPoleTop = 4.61f;
inline constexpr auto mastPoleTop = 6.12f;
inline constexpr auto hangingHeadRise = 1.317f;

// Vertices of the pole above this move up with its top.
inline constexpr auto poleStretchesAbove = 2.f;

// In the space of its SignalMount, with the front of a head towards plus z.
struct SignalVertex
{
    SignalMount mount() const { return (SignalMount) parts.values[0]; }
    int head() const { return parts.values[1]; }
    int lamp() const { return parts.values[2]; }

    Vec3 position;

    // Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;

    // sRGB; alpha is unused.
    eacp::GPU::UNorm8x4 colour;

    // A SignalMount, which head it belongs to, its signalLampOf() and a
    // SignalFinish.
    eacp::GPU::UInt8x4 parts;
};

static_assert(sizeof(SignalVertex) == 24);

// One pole with both ways to hold a head, and two heads.
struct SignalShapes
{
    eacp::Vector<SignalVertex> vertices;

    // Counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;
};

// Touches no GPU.
SignalShapes makeSignalShapes();
} // namespace blendiny::Render
