#pragma once

#include "Amenity.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.a". Throws std::runtime_error on malformed input.
Amenity readAmenity(const Miro::JSON& row);
} // namespace blendiny::World
