#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

namespace blendiny::Bridges
{
// The two steel towers on their piers, and the bents that carry the side spans. The
// bridge has to be cut into pieces already.
void addWilliamsburgTowers(Bridge& bridge, const World::Terrain& terrain);
} // namespace blendiny::Bridges
