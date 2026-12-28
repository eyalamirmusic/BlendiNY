#pragma once

#include "Points.h"

#include <optional>

namespace blendiny::World
{
struct ParkingStall
{
    PointXZ position;

    // The parked car's front points along the local z axis. See Angles.h.
    float yaw = 0.f;

    // Of the delivery vehicle that always stands here, numbered as ParkedCar::shell.
    std::optional<int> shell = {};
};

// One directed lane between intersections, in world space, metres and seconds.
struct TrafficLane
{
    // Unique in the city, and above zero.
    int id = 0;

    // The lane that continues this one. A few name a lane that does not exist.
    std::optional<int> next;

    // The intersection at the lane's end.
    std::optional<int> node;

    // Whether it obeys the signal phase of the streets that run across town.
    bool isCrosstown = false;
    bool hasSignal = false;

    // From the lane's end back to the stop line.
    float stopDistance = 0.f;
    float speed = 0.f;

    // At least two points, and may leave the tile.
    eacp::Vector<PointXZ> path;
    eacp::Vector<ParkingStall> stalls;
};
} // namespace blendiny::World
