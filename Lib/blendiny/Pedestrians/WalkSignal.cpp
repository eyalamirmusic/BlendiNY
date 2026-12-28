// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "WalkSignal.h"

#include <cmath>

namespace blendiny::Pedestrians
{
double secondsLeftToCross(Traffic::StreetAxis axis, double citySeconds)
{
    constexpr auto secondsToSetOff = 28.0;
    constexpr auto secondsToFinish = 42.0;
    constexpr auto uptownGreenStart = 44.0;

    auto greenStart = axis == Traffic::StreetAxis::Uptown ? uptownGreenStart : 0.0;
    auto seconds = std::fmod(citySeconds - greenStart, Traffic::signalCycleSeconds);

    if (seconds < 0.0)
        seconds += Traffic::signalCycleSeconds;

    return seconds < secondsToSetOff ? secondsToFinish - seconds : 0.0;
}
} // namespace blendiny::Pedestrians
