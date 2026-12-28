#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

namespace blendiny::Bridges
{
// Those that are drawn. The terrain is Manhattan's, where their columns stand.
eacp::Vector<Bridge> allBridges(const World::Terrain& terrain);
} // namespace blendiny::Bridges
