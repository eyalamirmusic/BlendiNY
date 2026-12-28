#include "LaneRandom.h"

namespace blendiny::Traffic
{
LaneRandom::LaneRandom(int laneId)
    : state((std::uint32_t) laneId * 711137u + 117u)
{
}

LaneRandom LaneRandom::withSeed(std::uint32_t seed)
{
    auto random = LaneRandom {};
    random.state = seed;
    return random;
}

double LaneRandom::next()
{
    state = state * 1664525u + 1013904223u;
    return state / 4294967296.0;
}
} // namespace blendiny::Traffic
