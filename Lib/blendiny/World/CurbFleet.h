#pragma once

#include "TrafficLane.h"

#include <blendiny/GameData/GameData.h>

#include <cstdint>
#include <map>

namespace blendiny::World
{
struct ParkedCar
{
    bool operator==(const ParkedCar&) const = default;

    PointXZ position;

    // The front points along the local z axis. See Angles.h.
    float yaw = 0.f;

    // From 0 up to CurbFleet::numShells: the number of a body in Blendi's list.
    int shell = 0;

    // sRGB-encoded, 0xRRGGBB.
    std::uint32_t colour = 0;
};

// The parked cars surveyed beside one lane.
struct CurbGroup
{
    // Matches laneChecksum when the lane is the one that was surveyed.
    std::uint16_t checksum = 0;

    // Positions are relative to the lane's first point.
    eacp::Vector<ParkedCar> cars;
};

std::uint16_t laneChecksum(PointXZ laneStart);

// Cars parked at the kerb, on top of those in TrafficLane::stalls.
struct CurbFleet
{
    static constexpr auto numShells = 14;

    // From curb-fleet.bin once inflated. Throws std::runtime_error when malformed.
    static CurbFleet parse(GameData::Bytes survey);
    static CurbFleet embedded();

    // In world space. Empty when the lane was not surveyed, or has changed since.
    eacp::Vector<ParkedCar> carsBeside(const TrafficLane& lane) const;

    // By lane id. Those from firstSohoLane up are in SohoLanes, not in a tile.
    static constexpr auto firstSohoLane = 93000;
    std::map<int, CurbGroup> groups;
};
} // namespace blendiny::World
