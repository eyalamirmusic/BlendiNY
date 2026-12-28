#include "WalkingSteps.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Sound
{
WalkingSteps::WalkingSteps(std::shared_ptr<const CityClips> clipsToUse,
                           std::uint32_t seed)
    : clips(std::move(clipsToUse))
    , random(seed)
{
}

std::optional<OneShot> WalkingSteps::advance(float seconds,
                                             const std::optional<Walk>& walk)
{
    secondsUntilNextStep = std::max(0.f, secondsUntilNextStep - seconds);

    if (!walk)
    {
        metresAtLastStep.reset();
        return {};
    }

    auto metres = walk->metresWalked;

    if (!metresAtLastStep || metres < *metresAtLastStep || walk->isAirborne)
        metresAtLastStep = metres;

    auto metresSinceStep = metres - *metresAtLastStep;

    if (metresSinceStep < metresPerStep)
        return {};

    if (secondsUntilNextStep > 0.f)
    {
        metresAtLastStep = metres - metresPerStep;
        return {};
    }

    metresAtLastStep = metres - std::fmod(metresSinceStep, metresPerStep);
    secondsUntilNextStep = leastSecondsApart;
    return makeStep(walk->underfoot);
}

void WalkingSteps::restart()
{
    metresAtLastStep.reset();
    secondsUntilNextStep = 0.f;
}

OneShot WalkingSteps::makeStep(FootstepClip clip)
{
    side = -side;

    auto step = OneShot {};
    step.clip = {clips, &(clips->footsteps.*clip)};
    step.settings.gain = .412f + .067f * (float) random.unit();
    step.settings.pan = .157f * side;
    step.settings.speed = .929f + .119f * (float) random.unit() + .019f * side;
    step.bus = Bus::Room;
    return step;
}
} // namespace blendiny::Sound
