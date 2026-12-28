#pragma once

#include "DrivenLanes.h"
#include "RoadGraph.h"

namespace blendiny::Traffic
{
// The lane alone, without its corner or merge. No legs when it is too short.
Road roadFrom(const DrivenLane& driven);

// Makes the road longer by a straight leg. The points must differ.
void addLeg(Road& road, World::PointXZ start, World::PointXZ end);

// Adds one leg per piece of the path, without those too short to have a direction.
void addLegs(Road& road, const eacp::Vector<World::PointXZ>& path);

// Bends the road's end into another street. The stop line stays where it is. False,
// with the road unchanged, when the corner does not fit the road.
bool turnAtCorner(Road& road, const World::LaneCorner& corner);

// Whether a road can merge into the one beside it before the junction that both lead
// to. Each must be one straight leg.
bool canMoveOver(const Road& road, const Road& target);

// Moves such a road over into the one beside it, and ends it there, before the stop
// line. Call it again once that line has moved.
void moveOver(Road& road, const Road& target);
} // namespace blendiny::Traffic
