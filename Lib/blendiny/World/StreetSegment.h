#pragma once

#include "Points.h"

namespace blendiny::World
{
// The values are Blendi's class codes. Only streets are used for driving.
enum class RoadClass
{
    Street = 1,
    Highway = 2,
    Bridge = 3,
    Tunnel = 4,
    Path = 6,
    StepStreet = 7,
    Driveway = 8,
    Ramp = 9,
    Alley = 10
};

enum class TravelDirection
{
    BothWays,
    StartToEnd,
    EndToStart
};

// A straight piece of a street's centreline, in world space and metres. It
// belongs to the tile that holds its midpoint.
struct StreetSegment
{
    PointXZ start;
    PointXZ end;

    // An index into CityPlan::streetNames.
    int street = 0;

    float halfWidth = 0.f;
    RoadClass roadClass = RoadClass::Street;
    TravelDirection direction = TravelDirection::BothWays;
};
} // namespace blendiny::World
