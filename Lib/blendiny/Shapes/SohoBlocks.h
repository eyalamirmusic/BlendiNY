#pragma once

#include <blendiny/World/Soho.h>

#include <cstdint>

namespace blendiny::Shapes
{
// From 0 up to 1, in the same sequence as the original's.
class SohoRandom
{
public:
    explicit SohoRandom(std::uint32_t seed)
        : state(seed)
    {
    }

    double next()
    {
        constexpr auto valuesOfState = 4294967296.0;
        state = state * 1664525u + 1013904223u;
        return state / valuesOfState;
    }

    int below(int count) { return (int) (next() * count); }

private:
    std::uint32_t state = 0;
};

float pavementWidthOf(const World::SohoBlock& block);

// From Broome up to Spring Street, which the original lays out by hand.
bool isGreenesCore(const World::SohoBlock& block);

// `across` is in metres from the centre line, eastwards or southwards, and `along` from
// the block's start.
World::PointXZ
    placeOnBlock(const World::SohoBlock& block, double across, double along);
} // namespace blendiny::Shapes
