#pragma once

#include "Furniture.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.f". Throws std::runtime_error on malformed input.
Furniture readFurniture(const Miro::JSON& row);
} // namespace blendiny::World
