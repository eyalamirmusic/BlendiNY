#pragma once

#include "SidewalkRoute.h"

#include <blendiny/Movement/Footprints.h>
#include <blendiny/World/Soho.h>

namespace blendiny::Pedestrians
{
// Above the ids of all the city's own routes.
constexpr auto firstSohoLoopId = 1 << 24;

// Two closed routes round each of SoHo's blocks, where the city's data has none. The
// first goes clockwise as seen on a map, next to the fronts, and the second goes the
// other way next to the kerb. Both bend round the buildings that stand further out
// than the fronts, and come closer together where little pavement is left.
eacp::Vector<SidewalkRoute> sohoLoops(const World::Soho& soho,
                                      const Movement::Footprints& footprints);
} // namespace blendiny::Pedestrians
