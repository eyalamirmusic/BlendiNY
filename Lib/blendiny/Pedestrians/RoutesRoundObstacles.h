#pragma once

#include "SidewalkRoute.h"

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Movement/CollisionWorld.h>

namespace blendiny::Pedestrians
{
// Keeps everyone out of the walls, which are rings in world metres, and out of the
// bridges' supports and the decks that are lower than a person. The city's data has
// the bridges' own footpaths on the ground below: those that run into the bridge are
// removed. Other routes go round what is in their way, at the same length and with
// the same walkers, or are removed where the sidewalk has no room for that. A route
// with nothing in its way does not change at all.
//
// The world must have its posts.
void keepOffObstacles(eacp::Vector<SidewalkRoute>& routes,
                      const eacp::Vector<Bridges::Bridge>& bridges,
                      const eacp::Vector<World::Ring>& walls,
                      const Movement::CollisionWorld& world);
} // namespace blendiny::Pedestrians
