#pragma once

namespace blendiny::Sound
{
// A value that closes the same fraction of the way to its target every sample.
struct Glide
{
    void jumpTo(float value) noexcept;

    // A value already on its way to this target keeps its pace.
    void moveTo(float value, double newFractionPerSample) noexcept;

    void advance() noexcept;
    bool isMoving() const noexcept { return current != target; }

    double current = 0.0;
    double target = 0.0;
    double fractionPerSample = 1.0;
};

// The fraction that covers 63.2% of the way in the time constant.
double glideFraction(double timeConstantSeconds, double sampleRate) noexcept;
} // namespace blendiny::Sound
