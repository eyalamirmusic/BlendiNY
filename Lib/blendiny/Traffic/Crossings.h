#pragma once

#include "RoadGraph.h"

namespace blendiny::Traffic
{
// Finds linked roads that cross or meet where the city's data has no junction for
// both, or has its stop lines too close. Moves lines, adds junctions where a road
// has none, and fills Road::conflicts.
void separateCrossingRoads(eacp::Vector<Road>& roads);
} // namespace blendiny::Traffic
