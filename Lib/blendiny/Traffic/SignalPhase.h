#pragma once

namespace blendiny::Traffic
{
enum class StreetAxis
{
    Crosstown,
    Uptown
};

enum class SignalPhase
{
    CrosstownGreen,
    CrosstownYellow,
    AllRed,
    UptownGreen,
    UptownYellow
};

enum class SignalLight
{
    Green,
    Yellow,
    Red
};

constexpr auto signalCycleSeconds = 88.0;

// Every signal in the city shows the same phase of one clock.
SignalPhase signalPhaseAt(double citySeconds);

SignalLight lightFor(StreetAxis axis, SignalPhase phase);
} // namespace blendiny::Traffic
