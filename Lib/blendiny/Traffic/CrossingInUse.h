#pragma once

#include "ActiveRoads.h"
#include "MotionPlan.h"
#include "PlayerCar.h"

namespace blendiny::Traffic
{
// A strip of road that vehicles stop short of while people walk over it. Metres.
struct CrossingInUse
{
    World::PointXZ centre;

    // Of length 1, in the direction in which people walk.
    World::PointXZ along;

    // From the centre to both ends, and to both sides.
    double halfSpan = 0.0;
    double halfDepth = 0.0;
};

// Stops the vehicle before the crossing, wherever its lane bends. One that stands on
// it already drives on.
void limitForCrossing(MotionPlan& plan,
                      const Vehicle& vehicle,
                      const ActiveRoads& roads,
                      const CrossingInUse& crossing);

// Whether the vehicle is off the crossing and can still stop before it.
bool canStopBefore(const Vehicle& vehicle,
                   const ActiveRoads& roads,
                   const CrossingInUse& crossing);

// The same for a car that follows no lane.
bool canStopBefore(const PlayerCar& car, const CrossingInUse& crossing);

// For whoever must not appear on the crossing.
PlayerCar obstacleOn(const CrossingInUse& crossing);
} // namespace blendiny::Traffic
