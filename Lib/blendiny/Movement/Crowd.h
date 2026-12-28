#pragma once

#include "CollisionWorld.h"

namespace blendiny::Movement
{
// Part of a walker's way, at most CollisionWorld::longestStep long.
struct Stride
{
    PlanVector from;

    // Where the world lets it end.
    PlanVector to;

    double seconds = 0.0;

    // As CollisionWorld::translate() takes it.
    float feet = 0.f;
};

// People whom a walker can bump into.
class Crowd
{
public:
    virtual ~Crowd() = default;

    // Pushes whoever is in the way, and returns where the stride ends: exactly
    // `stride.to` unless it touches someone, and never further back than its start.
    // The end is as clear of the world's walls as translate() leaves it.
    virtual PlanVector walkInto(const CollisionWorld& world,
                                const Stride& stride) = 0;
};
} // namespace blendiny::Movement
