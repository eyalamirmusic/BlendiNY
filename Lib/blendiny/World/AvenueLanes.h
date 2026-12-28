#pragma once

#include "Points.h"

#include <cstdint>
#include <optional>
#include <set>

namespace blendiny::World
{
// A lane beside one of the tiles' lanes, whose signal, stop line, speed and node
// it shares.
struct ExtraLane
{
    static constexpr auto busSlot = 5;

    // Below zero, and unique in the city.
    static int idFor(int mainLane, int slot) { return -mainLane - 65536 * slot; }

    int id() const { return idFor(mainLane, slot); }
    bool isForBuses() const { return slot == busSlot; }

    // The TrafficLane::id of the lane beside it.
    int mainLane = 0;

    // From 1 to busSlot. Slots 1 and 2 lie next to the main lane, and slots 3 and 4
    // beyond them.
    int slot = 0;

    // The lane that continues this one: a tile's lane or an extra one. One names a
    // lane that does not exist.
    std::optional<int> next;

    // A lane that leads into this one when it has no `next` of its own. Neither the
    // tiles nor AvenueLanes contain it.
    std::optional<int> continuedLane;

    // At least two points, in world space.
    eacp::Vector<PointXZ> path;
};

enum class TurnSide
{
    Left,
    Right
};

// A lane that turns into another street instead of going straight on.
struct LaneCorner
{
    int lane = 0;
    TurnSide side = TurnSide::Left;

    // The lane it turns into, and where on it the turn ends, in metres from its
    // start.
    int next = 0;
    float entryDistance = 0.f;

    // At least two points, in world space. The first cuts the lane short.
    eacp::Vector<PointXZ> path;
};

struct LaneEnd
{
    bool operator==(const LaneEnd&) const = default;

    // The intersection, and the metres from the lane's end back to the stop line.
    int node = 0;
    float stopDistance = 0.f;
};

// A correction to one of the tiles' lanes.
struct LaneRule
{
    // Whether to leave out the stall at this index of TrafficLane::stalls.
    bool removesStall(int index) const
    {
        return (removedStalls >> (index % 32) & 1u) != 0;
    }

    int lane = 0;
    bool isClosed = false;

    // The path becomes one straight line from its first point to its last.
    bool isStraightened = false;

    // These replace the lane's own values.
    std::optional<LaneEnd> end;
    std::optional<int> next;

    // One bit per stall.
    std::uint32_t removedStalls = 0;
};

// What the city's lanes have beyond the tiles' TrafficLanes.
struct AvenueLanes
{
    eacp::Vector<ExtraLane> extraLanes;
    eacp::Vector<LaneCorner> corners;
    eacp::Vector<LaneRule> rules;

    // The ids of the lanes without vans or trucks.
    std::set<int> parkways;

    // Rows left out because the tiles have no such lane, or have it elsewhere.
    int numDroppedRows = 0;
};
} // namespace blendiny::World
