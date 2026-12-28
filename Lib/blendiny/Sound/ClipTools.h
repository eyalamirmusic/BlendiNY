#pragma once

#include "ClipBank.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// What the generated clips are made with.
namespace blendiny::Sound
{
inline constexpr auto tau = 2.0 * std::numbers::pi;

struct OnePole
{
    void follow(double input) { value += amount * (input - value); }

    double amount = 1.0;
    double value = 0.0;
};

// Neighbouring frequency bands of one noise sample.
struct NoiseBands
{
    double low = 0.0;
    double mid = 0.0;
    double high = 0.0;
};

// A short sine that rises in pitch as it dies away.
struct Bubble
{
    int start = 0;
    int numSamples = 0;
    double hz = 0.0;
    double level = 0.0;

    // Per sample.
    double pitchRise = 0.0;
    double fadeIn = 1.0;
    double decay = 1.0;

    double silentBelow = 0.0;
};

Clip makeSilence(double seconds);

double edgeFade(int index, int numSamples, double fadeIn, double fadeOut);

// Adds to what the clip holds. The part past the clip's end is dropped.
void addBubble(Clip& clip, const Bubble& bubble);

// Falls from 1 by a factor of e every 1 / rate seconds.
inline double decay(double time, double rate)
{
    return std::exp(-rate * time);
}

// Rises from 0 towards 1.
inline double swell(double time, double rate)
{
    return 1.0 - decay(time, rate);
}

inline double sine(double time, double hz)
{
    return std::sin(tau * hz * time);
}

// Rises from 0 to 1 halfway through and falls back to 0.
inline double arch(double time, double seconds)
{
    return std::sin(std::numbers::pi * time / seconds);
}

// Calls formula(seconds, NoiseBands) for each sample. Takes one draw per sample
// even when the formula ignores the noise.
template <typename Formula>
Clip strike(RandomStream& random, double seconds, Formula&& formula)
{
    auto clip = makeSilence(seconds);
    auto numSamples = clip.samples.size();

    auto low = OnePole {.061};
    auto mid = OnePole {.32};
    auto high = OnePole {.7};

    for (auto i = 0; i < numSamples; ++i)
    {
        auto noise = random.white();
        low.follow(noise);
        mid.follow(noise);
        high.follow(noise);

        auto bands =
            NoiseBands {low.value, mid.value - low.value, high.value - mid.value};
        auto time = (double) i / clip.sampleRate;

        clip.samples[i] =
            (float) (formula(time, bands) * edgeFade(i, numSamples, 69.0, 210.0));
    }

    return clip;
}
} // namespace blendiny::Sound
