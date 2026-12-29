#pragma once

#include "SohoBlocks.h"

namespace blendiny::Shapes
{
// Metres.
constexpr auto sohoKerbStoneWidth = 0.23f;

enum class SlabStone
{
    Granite,
    Bluestone,
    Cement,
    Kerb
};

constexpr int numTintsOf(SlabStone stone)
{
    return stone == SlabStone::Granite ? 4 : 3;
}

// A rectangle in world metres, up to the middle of the joints around it.
struct SohoSlab
{
    bool operator==(const SohoSlab&) const = default;

    World::PointXZ middle() const;

    World::PointXZ northWest;
    World::PointXZ southEast;
    SlabStone stone = SlabStone::Granite;

    // From 0, below numTintsOf().
    int tint = 0;

    // Along each axis -1 or 1 where that side is a kerb, and 0 where neither is.
    World::PointXZ towardsRoad;
};

// Everything between SoHo's kerbs and its building fronts, once: along every block a
// row of kerb stones and two rows of slabs whose stone changes with the lots, and
// plain slabs around the crossings. Always the same.
eacp::Vector<SohoSlab> sohoSlabs(const World::Soho& soho);

// For what the original places on a block once its slabs lie there.
SohoRandom randomAfterSlabs(const World::SohoBlock& block, const World::Soho& soho);
} // namespace blendiny::Shapes
