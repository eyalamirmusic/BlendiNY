#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/liberty.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace HuntPedestal
{
constexpr auto granite = Shapes::SrgbColour {0x94, 0x7e, 0x68};
constexpr auto stone = Shapes::SrgbColour {0xae, 0x9b, 0x86};
constexpr auto paleStone = Shapes::SrgbColour {0xb9, 0xaf, 0x9e};
constexpr auto capStone = Shapes::SrgbColour {0xd1, 0xbd, 0x9e};

// The roof of the fort, where the pedestal starts.
constexpr auto foot = 8.61f;

constexpr auto top = 46.95f;

struct Flight
{
    // The middle of its lower end, at the height of the lower floor.
    eacp::Maths::Vec3 start;

    // Level, of length 1.
    eacp::Maths::Vec3 uphill;

    float length = 0.f;
    float rise = 0.f;
    float width = 0.f;
    int numSteps = 1;

    // Below the lower floor.
    float depth = 0.f;
};

// From the lowest up. The upper floor is one more step above the last.
eacp::Vector<Slab> stepsOf(const Flight& flight);
} // namespace HuntPedestal

// The Statue of Liberty's pedestal and the terraces below it, around the statue's
// axis.
eacp::Vector<Solid> huntPedestal();
} // namespace blendiny::Landmarks
