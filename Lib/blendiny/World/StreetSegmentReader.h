#pragma once

#include "StreetSegment.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "r". Throws std::runtime_error on malformed input.
StreetSegment readStreetSegment(const Miro::JSON& row);
} // namespace blendiny::World
