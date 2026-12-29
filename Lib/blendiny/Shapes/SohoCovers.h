#pragma once

#include "SohoBlocks.h"

#include <array>

namespace blendiny::Shapes
{
enum class CoverKind
{
    Sewer,
    Water,
    Electric,

    // Small, and in the sidewalk.
    Valve
};

// A round iron cover, in world metres.
struct SohoCover
{
    static constexpr auto numCutCorners = 32;

    bool operator==(const SohoCover&) const = default;

    World::PointXZ middle;
    CoverKind kind = CoverKind::Sewer;

    // Of the iron.
    float radius = 0.f;

    // Radians about Y.
    float turn = 0.f;

    // From the middle to the rough edge of the cut around the iron, evenly spaced and
    // counter-clockwise from +x seen from above, before the turn.
    std::array<float, numCutCorners> cutRadii {};
};

// Those in the road and in the sidewalks of one block. Always the same.
eacp::Vector<SohoCover> sohoCoversOf(const World::SohoBlock& block,
                                     const World::Soho& soho);
} // namespace blendiny::Shapes
