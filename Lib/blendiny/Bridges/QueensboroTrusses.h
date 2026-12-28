#pragma once

#include "Bridge.h"

namespace blendiny::Bridges
{
// The two cantilever trusses, from one anchorage to the other. Needs a bridge that is
// cut into pieces already, and its towers to hold the upper chords.
void addQueensboroTrusses(Bridge& bridge);
} // namespace blendiny::Bridges
