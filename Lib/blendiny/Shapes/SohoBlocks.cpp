// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SohoBlocks.h"

#include <cmath>

namespace blendiny::Shapes
{
using World::PointXZ;
using World::Soho;
using World::SohoBlock;

float pavementWidthOf(const SohoBlock& block)
{
    return block.runsAlongX ? Soho::eastWestPavementWidth
                            : Soho::northSouthPavementWidth;
}

bool isGreenesCore(const SohoBlock& block)
{
    return block.street == "Greene Street" && block.start == PointXZ {}
           && std::abs(block.length - 145.f) < 0.2f;
}

PointXZ placeOnBlock(const SohoBlock& block, double across, double along)
{
    auto [x, z] = block.start;

    if (block.runsAlongX)
        return {(float) (x + along), (float) (z + across)};

    return {(float) (x + across), (float) (z - along)};
}
} // namespace blendiny::Shapes
