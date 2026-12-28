#pragma once

#include "Bridge.h"

namespace blendiny::Bridges
{
// The stiffening trusses, cables and hangers. The bridge has to be cut into pieces
// already.
void addWilliamsburgSuspension(Bridge& bridge);
void addGeorgeWashingtonSuspension(Bridge& bridge);
} // namespace blendiny::Bridges
