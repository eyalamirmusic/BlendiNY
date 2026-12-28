#pragma once

#include "AvenueLanes.h"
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

// Adds what goes with the lanes of laneTilesWithSoho(): Broadway's three lanes, West
// Broadway's fork and turn, and a second lane each way on Canal Street, which merges
// back into the first. Takes the lanes read for the same tiles.
AvenueLanes avenueLanesWithSoho(AvenueLanes lanes, const eacp::Vector<Tile>& tiles);

// Whether a car parked there beside a lane of the tiles would stand in one of
// Broadway's added lanes.
bool isOnBroadwaysAddedLane(int laneBeside, PointXZ position);
} // namespace blendiny::World
