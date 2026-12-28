#pragma once

#include <blendiny/World/Tile.h>

namespace blendiny::Shapes
{
// The archive has asphalt on the river above a tunnel. This takes out each connected
// piece of a tile's asphalt that is outside the shoreline and follows a tunnel, unless
// a bridge is nearer.
class TunnelRoads
{
public:
    explicit TunnelRoads(eacp::Vector<World::Ring> shorelineToUse);

    // A tunnel can be listed in a neighbour of the tile it crosses, so add all tiles
    // before the first removeFrom().
    void add(const World::Tile& tile);

    void removeFrom(World::Tile& tile) const;

private:
    eacp::Vector<World::Ring> shoreline;
    eacp::Vector<World::StreetSegment> tunnels;
    eacp::Vector<World::StreetSegment> bridges;
};
} // namespace blendiny::Shapes
