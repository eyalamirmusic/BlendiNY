#pragma once

#include <blendiny/Traffic/RoadGraph.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

namespace TrafficTests
{
inline bool isNear(double value, double expected, double tolerance = 0.001)
{
    return std::abs(value - expected) <= tolerance;
}

inline bool isNearPoint(blendiny::World::PointXZ point,
                        blendiny::World::PointXZ expected,
                        double tolerance = 0.001)
{
    return isNear(point.x, expected.x, tolerance)
           && isNear(point.z, expected.z, tolerance);
}

inline double directionCosine(blendiny::World::PointXZ a, blendiny::World::PointXZ b)
{
    return (double) a.x * b.x + (double) a.z * b.z;
}

// Without a junction, a signal or a successor.
inline blendiny::World::TrafficLane
    laneAlong(int id, eacp::Vector<blendiny::World::PointXZ> path)
{
    auto lane = blendiny::World::TrafficLane {};
    lane.id = id;
    lane.speed = 7.8f;
    lane.path = std::move(path);
    return lane;
}

inline blendiny::World::TrafficLane withNext(blendiny::World::TrafficLane lane,
                                             int next)
{
    lane.next = next;
    return lane;
}

// Its roads have the order of the lanes.
inline blendiny::Traffic::RoadGraph
    graphOf(eacp::Vector<blendiny::World::TrafficLane> lanes)
{
    auto tile = blendiny::World::Tile {};
    tile.trafficLanes = std::move(lanes);
    return blendiny::Traffic::RoadGraph {eacp::Vector<blendiny::World::Tile> {tile}};
}
} // namespace TrafficTests
