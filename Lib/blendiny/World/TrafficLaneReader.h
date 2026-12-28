#pragma once

#include "TrafficLane.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.v". Throws std::runtime_error on malformed input.
TrafficLane readTrafficLane(const Miro::JSON& row);
} // namespace blendiny::World
