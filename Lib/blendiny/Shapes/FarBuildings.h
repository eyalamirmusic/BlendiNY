#pragma once

#include "BuildingPrisms.h"

#include <blendiny/World/FarLand.h>

namespace blendiny::Shapes
{
struct FarTier
{
    Prism prism;

    // World::FarBuilding::paint, which some roofs change.
    int paint = 0;
};

// From the lowest up, each reaching a metre into the one below. The first goes
// down to sea level, so that it meets sloping ground.
eacp::Vector<FarTier> tiersOf(const World::FarBuilding& building);

Prism prismOf(const World::WaterfrontBlock& block);
} // namespace blendiny::Shapes
