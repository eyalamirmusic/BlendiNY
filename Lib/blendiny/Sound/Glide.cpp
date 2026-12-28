#include "Glide.h"

#include <cmath>

namespace blendiny::Sound
{
namespace
{
constexpr auto inaudibleDifference = 1.e-6;
} // namespace

void Glide::jumpTo(float value) noexcept
{
    current = value;
    target = value;
}

void Glide::moveTo(float value, double newFractionPerSample) noexcept
{
    if (target == value)
        return;

    target = value;
    fractionPerSample = newFractionPerSample;
}

void Glide::advance() noexcept
{
    current += (target - current) * fractionPerSample;

    if (std::abs(target - current) <= inaudibleDifference)
        current = target;
}

double glideFraction(double timeConstantSeconds, double sampleRate) noexcept
{
    auto numSamples = timeConstantSeconds * sampleRate;
    return numSamples > 0.0 ? 1.0 - std::exp(-1.0 / numSamples) : 1.0;
}
} // namespace blendiny::Sound
