#pragma once

#include <cstdint>

namespace blendiny::Traffic
{
// Blendi's generator: the same lane always gives the same numbers.
class LaneRandom
{
public:
    explicit LaneRandom(int laneId);

    // For anything that is not a lane and has its own seed.
    static LaneRandom withSeed(std::uint32_t seed);

    // From 0 up to but not including 1.
    double next();

private:
    LaneRandom() = default;

    std::uint32_t state = 0;
};
} // namespace blendiny::Traffic
