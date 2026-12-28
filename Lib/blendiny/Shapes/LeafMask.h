#pragma once

#include <blendiny/World/Tree.h>

#include <eacp/Core/Utils/Containers.h>

#include <cstdint>

namespace blendiny::Shapes
{
struct LeafTexel
{
    // The share of the texel that leaves and stems cover.
    std::uint8_t coverage = 0;

    // Multiplies the colour of a leaf: 128 leaves it alone.
    std::uint8_t tone = 128;
};

struct LeafMaskLevel
{
    const LeafTexel& at(int x, int y) const { return texels[y * size + x]; }

    // The share of the texels that a cut at half coverage keeps.
    float shareKept() const;

    int size = 0;
    eacp::Vector<LeafTexel> texels;
};

// One twig with its leaves, seen flat. It grows from the middle of the first row.
struct LeafMask
{
    // Every level halves the one before, down to a single texel, and keeps as
    // much of itself at a cut at half coverage, so that leaves do not thin out.
    eacp::Vector<LeafMaskLevel> levels;
};

inline constexpr auto leafMaskSize = 256;

LeafMask leafMaskOf(World::CrownForm form);
} // namespace blendiny::Shapes
