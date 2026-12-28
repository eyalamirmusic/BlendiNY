#pragma once

#include <algorithm>
#include <limits>

namespace blendiny::Traffic
{
// The nearest vehicle ahead on the same roads.
struct Leader
{
    // Metres the follower may still move: the free road between them, less the
    // space that cars keep when standing.
    double gap = 0.0;

    double speed = 0.0;
};

// What one vehicle may do in the next step. Every rule can only tighten it.
struct MotionPlan
{
    static constexpr auto unlimited = std::numeric_limits<double>::infinity();

    void limitRoom(double metres) { room = std::min(room, metres); }
    void limitSpeed(double metresPerSecond)
    {
        speed = std::min(speed, metresPerSecond);
    }

    // Metres it may still move.
    double room = unlimited;

    // Metres per second to aim for.
    double speed = unlimited;
};
} // namespace blendiny::Traffic
