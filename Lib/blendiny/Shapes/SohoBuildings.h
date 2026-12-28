#pragma once

#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Tile.h>

namespace blendiny::Shapes
{
// One building per BIN, in ascending order, described by its first front, heroes
// before lots. A footprint without a front is left out.
eacp::Vector<World::Building> sohoBuildings(const World::Soho& soho,
                                            const World::CityPlan& plan);
} // namespace blendiny::Shapes
