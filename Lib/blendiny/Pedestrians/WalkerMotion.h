#pragma once

#include "SidewalkRoutes.h"

namespace blendiny::Pedestrians
{
// How far from the route's middle line its walkers can be.
constexpr auto widestLane = 0.388 + 0.026;

// Nothing while the walker is in a hole of the route.
std::optional<WalkerPose> poseOnRoute(const SidewalkRoute& route,
                                      const WalkerIdentity& walker,
                                      double citySeconds);
} // namespace blendiny::Pedestrians
