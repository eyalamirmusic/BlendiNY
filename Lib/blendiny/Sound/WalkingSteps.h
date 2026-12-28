#pragma once

#include "CityEvents.h"

#include <optional>

namespace blendiny::Sound
{
// The clip for one kind of ground.
using FootstepClip = Clip Footsteps::*;

struct Walk
{
    // Only grows during a walk.
    double metresWalked = 0.0;

    bool isAirborne = false;

    FootstepClip underfoot = &Footsteps::concrete;
};

// The player's own footsteps, left and right in turn. Main thread only.
class WalkingSteps
{
public:
    static constexpr auto metresPerStep = 0.714;

    // Someone running takes longer strides instead of quicker steps.
    static constexpr auto leastSecondsApart = 0.174f;

    WalkingSteps(std::shared_ptr<const CityClips> clipsToUse, std::uint32_t seed);

    // The step to start now, if any. Call once a frame, without a walk when the
    // player is not on foot.
    std::optional<OneShot> advance(float seconds, const std::optional<Walk>& walk);

    // Call when the city is unmuted. The next step is a whole step away.
    void restart();

private:
    OneShot makeStep(FootstepClip clip);

    std::shared_ptr<const CityClips> clips;
    RandomStream random;

    std::optional<double> metresAtLastStep;
    float secondsUntilNextStep = 0.f;
    float side = 1.f;
};
} // namespace blendiny::Sound
