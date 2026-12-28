#pragma once

#include "RoadGraph.h"
#include "VehicleKind.h"

namespace blendiny::Traffic
{
// A junction kept clear for one vehicle. Others of its stream may still enter.
struct JunctionHold
{
    // The road that the vehicle enters the junction from.
    RoadIndex road = 0;

    // Holds until the vehicle's metresTravelled passes this.
    double releasedAt = 0.0;
};

// Metres and seconds.
struct Vehicle
{
    VehicleSize size() const { return sizeOf(kind.shell); }
    bool isBraking() const { return brakeLampSeconds > 0.0; }

    VehicleKind kind;

    // The middle of the vehicle. Past the road's end once it has nowhere to go.
    RoadPlace place;

    double speed = 0.0;

    // What it drives at when nothing is in its way.
    double cruisingSpeed = 0.0;

    double metresTravelled = 0.0;

    // How long the brake lamps stay on.
    double brakeLampSeconds = 0.0;

    eacp::Vector<JunctionHold> holds;

    // How long only crossing traffic has kept it at a stop line.
    double secondsGivingWay = 0.0;

    // How long it has stood, whatever the reason.
    double secondsStanding = 0.0;

    // On a road that merges: whether there was a gap for it, which others now keep
    // free on both lanes, and how long it has looked for one.
    bool isMerging = false;
    double secondsAskingToMerge = 0.0;

    // Its own for as long as the fleet lives. The fleet sets it.
    int number = 0;
};
} // namespace blendiny::Traffic
