#pragma once

#include "RoadMarking.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.m". Throws std::runtime_error on malformed input.
RoadMarking readRoadMarking(const Miro::JSON& row);
} // namespace blendiny::World
