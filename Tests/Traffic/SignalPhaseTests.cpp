#include "Common.h"

#include <blendiny/Traffic/SignalPhase.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace SignalPhaseTests
{
struct PhaseChange
{
    double seconds;
    SignalPhase before;
    SignalPhase after;
};

constexpr PhaseChange changes[] = {
    {0.0, SignalPhase::AllRed, SignalPhase::CrosstownGreen},
    {38.0, SignalPhase::CrosstownGreen, SignalPhase::CrosstownYellow},
    {42.0, SignalPhase::CrosstownYellow, SignalPhase::AllRed},
    {44.0, SignalPhase::AllRed, SignalPhase::UptownGreen},
    {82.0, SignalPhase::UptownGreen, SignalPhase::UptownYellow},
    {86.0, SignalPhase::UptownYellow, SignalPhase::AllRed},
};

auto tBoundaries = test("SignalPhase/changesAtEachBoundaryOfEveryCycle") = []
{
    for (auto cycle: {-1, 0, 1, 1000})
    {
        for (auto change: changes)
        {
            auto seconds = cycle * signalCycleSeconds + change.seconds;
            check(signalPhaseAt(seconds - 0.001) == change.before);
            check(signalPhaseAt(seconds) == change.after);
        }
    }
};

auto tLights = test("SignalPhase/onlyOneAxisIsNotRed") = []
{
    auto shows = [](SignalPhase phase, SignalLight crosstown, SignalLight uptown)
    {
        return lightFor(StreetAxis::Crosstown, phase) == crosstown
               && lightFor(StreetAxis::Uptown, phase) == uptown;
    };

    check(shows(SignalPhase::CrosstownGreen, SignalLight::Green, SignalLight::Red));
    check(
        shows(SignalPhase::CrosstownYellow, SignalLight::Yellow, SignalLight::Red));
    check(shows(SignalPhase::AllRed, SignalLight::Red, SignalLight::Red));
    check(shows(SignalPhase::UptownGreen, SignalLight::Red, SignalLight::Green));
    check(shows(SignalPhase::UptownYellow, SignalLight::Red, SignalLight::Yellow));
};
} // namespace SignalPhaseTests
