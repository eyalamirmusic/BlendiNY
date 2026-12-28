#pragma once

#include "Clip.h"

namespace blendiny::Sound
{
// What the player's car is heard through. All but the motor loops peak at .932
// and are silent at both ends.
struct VehicleClips
{
    // Motor loops of a quarter second, played faster as the car speeds up.
    Clip inverter;
    Clip gear;

    // Getting in and out.
    Clip doorLatch;
    Clip doorSwing;
    Clip doorClose;
    Clip seatBelt;

    // One click of the indicator.
    Clip relay;

    // Layers of a collision, from a wheel meeting a curb to breaking glass.
    Clip axle;
    Clip bumper;
    Clip bodywork;
    Clip fragments;

    // A loop of 7.4 m of stone paving.
    Clip setts;

    // Loops of a skid, of tyres rolling and of metal dragging.
    Clip rubber;
    Clip contact;
    Clip scrape;
};

// Computes every clip, always with the same samples. Slow enough to keep off
// the audio thread.
VehicleClips makeVehicleClips();
} // namespace blendiny::Sound
