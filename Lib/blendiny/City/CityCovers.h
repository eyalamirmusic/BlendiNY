#pragma once

#include <blendiny/Render/CutCells.h>
#include <blendiny/World/Tile.h>

namespace blendiny::City
{
// The cells whose iron cover lies whole on the tile's asphalt, away from kerbs, SoHo's
// cobbles and highway lanes, for RoadWearMap::addCover(). Painted crossings run over
// covers, as in the original.
eacp::Vector<Render::CutCell> cityCoversOf(const World::Tile& tile,
                                           const Render::CellCovers& covers);
} // namespace blendiny::City
