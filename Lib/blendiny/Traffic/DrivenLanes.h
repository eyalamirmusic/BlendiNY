#pragma once

#include <blendiny/World/AvenueLanes.h>
#include <blendiny/World/Tile.h>

#include <optional>

namespace blendiny::Traffic
{
// A lane with every correction applied, ready to become a road.
struct DrivenLane
{
    World::TrafficLane lane;
    World::TileKey tile;

    // Of the tile's lane that it is, or runs beside.
    int mainLane = 0;

    // Turns the lane's end into another street instead of going on to `lane.next`.
    std::optional<World::LaneCorner> corner;

    // The id of the lane beside it that it merges into before its end.
    std::optional<int> mergesInto;
};

// The tiles' lanes, in their order, without the closed ones, and then the extra ones
// that end where the lane beside them ends too, or that have room to merge into it.
// Those for buses are left out. Corners out of a lane that leads into SoHo are left out, as are
// those into a missing lane. A lane that forks has its twin at the end.
eacp::Vector<DrivenLane> drivenLanesOf(const eacp::Vector<World::Tile>& tiles,
                                       const World::AvenueLanes& avenueLanes);
} // namespace blendiny::Traffic
