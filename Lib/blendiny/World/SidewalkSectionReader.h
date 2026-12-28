#pragma once

#include "SidewalkSection.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.p". Throws std::runtime_error on malformed input.
SidewalkSection readSidewalkSection(const Miro::JSON& row);
} // namespace blendiny::World
