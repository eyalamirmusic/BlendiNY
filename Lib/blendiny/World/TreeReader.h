#pragma once

#include "Tree.h"

#include <Miro/Json.h>

namespace blendiny::World
{
// One row of a tile's "d.t". Throws std::runtime_error on malformed input.
Tree readTree(const Miro::JSON& row);
} // namespace blendiny::World
