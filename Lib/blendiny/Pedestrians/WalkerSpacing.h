#pragma once

#include <cstdint>

namespace blendiny::Pedestrians
{
std::uint32_t routeSeedOf(int route);

// Metres between two walkers of a stream, by the id of a route of the tiles.
double walkerSpacingOf(int route);
} // namespace blendiny::Pedestrians
