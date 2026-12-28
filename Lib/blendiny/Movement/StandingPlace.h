#pragma once

#include "CollisionWorld.h"

#include <optional>

namespace blendiny::Movement
{
struct StandingPlace
{
    World::PointXZ position;

    // The height of the ground there, not of the eye.
    float floor = 0.f;
};

// How far from the wanted point a place is looked for, in metres.
inline constexpr auto standingPlaceReach = 101.92f;

// `wanted` itself if a walker can start there, otherwise a place on one of the
// nearest rings around it. Never on a building lot, though a walker may walk there.
// Looks towards `yaw` first, in radians: 0 is -z, a quarter turn +x.
std::optional<StandingPlace> findStandingPlace(const CollisionWorld& world,
                                               World::PointXZ wanted,
                                               double yaw = 0.0);
} // namespace blendiny::Movement
