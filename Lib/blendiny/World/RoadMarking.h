#pragma once

#include "Points.h"

namespace blendiny::World
{
// The values are Blendi's marking codes.
enum class MarkingType
{
    Crosswalk = 0,
    StopBar = 1,
    DoubleYellowLine = 2,
    DashedLine = 3,
    GreenBikeLane = 4,
    BikeLane = 5,
    SharedLane = 6,
    BusLane = 7,
    SolidLine = 9
};

// A painted rectangle in world space: metres, with its length along the local z
// axis of its yaw and its width along the local x axis. See Angles.h.
struct RoadMarking
{
    MarkingType type = MarkingType::Crosswalk;
    PointXZ centre;
    float yaw = 0.f;
    float length = 0.f;
    float width = 0.f;

    // How far a crosswalk's bars shift along local z per metre along local x.
    float skew = 0.f;

    bool isYellow = false;
};
} // namespace blendiny::World
