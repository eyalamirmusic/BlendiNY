#pragma once

#include <blendiny/World/Soho.h>
#include <blendiny/World/Tile.h>

namespace blendiny::Shapes
{
// The roads and pavements of SoHo's rectangle, where the archive's tiles have no
// ground. In ascending order of key, with no buildings. The archive has tiles
// with the same keys: append these layers to theirs.
eacp::Vector<World::Tile> sohoGround(const World::Soho& soho);
} // namespace blendiny::Shapes
