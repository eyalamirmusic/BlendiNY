#include "SignalPhase.h"

#include <cmath>

namespace blendiny::Traffic
{
namespace
{
double secondsIntoCycle(double citySeconds)
{
    auto seconds = std::fmod(citySeconds, signalCycleSeconds);
    return seconds < 0.0 ? seconds + signalCycleSeconds : seconds;
}
} // namespace

SignalPhase signalPhaseAt(double citySeconds)
{
    auto seconds = secondsIntoCycle(citySeconds);

    if (seconds < 38.0)
        return SignalPhase::CrosstownGreen;

    if (seconds < 42.0)
        return SignalPhase::CrosstownYellow;

    if (seconds < 44.0)
        return SignalPhase::AllRed;

    if (seconds < 82.0)
        return SignalPhase::UptownGreen;

    if (seconds < 86.0)
        return SignalPhase::UptownYellow;

    return SignalPhase::AllRed;
}

SignalLight lightFor(StreetAxis axis, SignalPhase phase)
{
    auto isCrosstown = axis == StreetAxis::Crosstown;

    if (phase
        == (isCrosstown ? SignalPhase::CrosstownGreen : SignalPhase::UptownGreen))
        return SignalLight::Green;

    if (phase
        == (isCrosstown ? SignalPhase::CrosstownYellow : SignalPhase::UptownYellow))
        return SignalLight::Yellow;

    return SignalLight::Red;
}
} // namespace blendiny::Traffic
