#pragma once

#include <blendiny/World/Surface.h>
#include <blendiny/World/Tile.h>

namespace PlayerInTrafficTests
{
inline blendiny::World::StreetSegment oneWayStreet(blendiny::World::PointXZ start,
                                                   blendiny::World::PointXZ end)
{
    auto street = blendiny::World::StreetSegment {};
    street.start = start;
    street.end = end;
    street.halfWidth = 5.f;
    street.direction = blendiny::World::TravelDirection::StartToEnd;
    return street;
}

// Corners from 0 to 160 m, inside a tile.
inline blendiny::World::GroundLayer asphalt(blendiny::World::PointXZ from,
                                            blendiny::World::PointXZ to)
{
    auto road = blendiny::World::GroundLayer {};
    road.surface = (int) blendiny::World::Surface::Asphalt;
    road.points = {{from.x, from.z}, {to.x, from.z}, {to.x, to.z}, {from.x, to.z}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};
    return road;
}
} // namespace PlayerInTrafficTests
