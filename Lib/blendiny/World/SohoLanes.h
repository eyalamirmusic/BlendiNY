#pragma once

#include "Tile.h"

#include <map>

namespace blendiny::World
{
// The through lanes of SoHo's streets, where the archive's tiles have none. Each
// begins where a lane of the tiles ends, or goes on into one.
struct SohoLanes
{
    static SohoLanes create();

    eacp::Vector<TrafficLane> lanes;

    // The lane of `lanes` that continues a lane of the tiles, by the ids of both.
    std::map<int, int> entries;
};

// Tiles with nothing but lanes: those of `tiles`, which lead on into SoHo's.
eacp::Vector<Tile> laneTilesWithSoho(const eacp::Vector<Tile>& tiles);
} // namespace blendiny::World
