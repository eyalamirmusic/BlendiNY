#pragma once

#include "TrafficLane.h"

namespace blendiny::World
{
// The parking stalls along West Broadway, Broadway and the outer blocks of the
// streets that cross them. CurbFleet has the cars on SoHo's other blocks. Takes
// SoHo's own lanes.
void addSohoStalls(eacp::Vector<TrafficLane>& lanes);
} // namespace blendiny::World
