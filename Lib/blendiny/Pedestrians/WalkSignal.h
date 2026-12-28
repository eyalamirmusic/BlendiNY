#pragma once

#include <blendiny/Traffic/SignalPhase.h>

namespace blendiny::Pedestrians
{
// How long the people who follow this street's green have left to reach the far kerb,
// or 0 while nobody may set off. It becomes 0 before the time is up: they may finish,
// but not start.
double secondsLeftToCross(Traffic::StreetAxis axis, double citySeconds);
} // namespace blendiny::Pedestrians
