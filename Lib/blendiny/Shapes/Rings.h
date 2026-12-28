#pragma once

#include <blendiny/World/Points.h>

namespace blendiny::Shapes
{
// Metres out from a wall to where the ground beside it is measured.
inline constexpr auto kerbDistance = 0.22f;

// Positive when (-dz, dx) along the ring's edges points into it.
double twiceSignedArea(const World::Ring& ring);

bool isInside(const World::Ring& ring, World::PointXZ point);
} // namespace blendiny::Shapes
