#pragma once

#include "Points.h"

namespace blendiny::World
{
// One tile's part of a route that walkers follow, in world space and metres. Some
// routes have gaps between their sections, or stop short of their length.
struct SidewalkSection
{
    // Shared by the route's sections. Its remainder by 5 is how busy it is.
    int route = 0;

    // How far along the route this section begins.
    float start = 0.f;

    // Of the whole route, one way.
    float routeLength = 0.f;

    // Otherwise the route is walked there and back.
    bool isLoop = false;

    // At least two points, and may leave the tile.
    eacp::Vector<PointXZ> path;
};
} // namespace blendiny::World
