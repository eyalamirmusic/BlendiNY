#pragma once

#include "Tile.h"

namespace blendiny::World
{
// Adds the traffic lights of SoHo's West Broadway and Broadway, which the archive's
// tiles leave out. The original has none on the streets between them.
void addSohoSignals(eacp::Vector<Tile>& tiles);
} // namespace blendiny::World
