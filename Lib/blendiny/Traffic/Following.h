#pragma once

#include "ActiveRoads.h"
#include "Fleet.h"
#include "MotionPlan.h"
#include "Viewer.h"

#include <optional>

namespace blendiny::Traffic
{
// One step plans every vehicle, then drives every vehicle, then calls
// Fleet::updateRoads(). Stop lines and exits tighten a plan before drive(). Whoever
// adds vehicles keeps their bodies apart, and removes those past a road's end.

// Reads the fleet's roads, so call it before any vehicle of the step has moved.
std::optional<Leader>
    findLeader(const Fleet& fleet, const ActiveRoads& roads, VehicleIndex follower);

// Keeps to the vehicle's cruising speed and behind its leader.
MotionPlan planBehind(const Vehicle& vehicle, const std::optional<Leader>& leader);

// Slows the vehicle down for the corner that it drives towards or through.
void limitForCorner(MotionPlan& plan,
                    const Vehicle& vehicle,
                    const ActiveRoads& roads);

// Stops the vehicle short of a viewer on foot. The road height is in world metres,
// under the vehicle.
void limitForWalker(MotionPlan& plan,
                    const Vehicle& vehicle,
                    const RoadPose& pose,
                    float roadHeight,
                    const Viewer& viewer);

// Stops the vehicle within that many metres.
void stopBeforeWalker(MotionPlan& plan, double room);

// Moves the vehicle by one step of at most 0.1 seconds, over road ends too. Without
// a successor it goes on past the end of its road. One that has travelled 0 m slows
// to its plan's speed at once, so it may be added at cruising speed.
void drive(Vehicle& vehicle,
           const MotionPlan& plan,
           const ActiveRoads& roads,
           double seconds);
} // namespace blendiny::Traffic
