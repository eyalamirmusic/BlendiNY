#pragma once

#include "Glide.h"

#include <eacp/Core/Utils/Containers.h>

#include <optional>

namespace blendiny::Sound
{
enum class Bus
{
    // Straight to the output: no master, limiter, hold or mute.
    Direct,

    Dry,

    // Heard in the reflections as well.
    Room,

    Street,

    // The player's car, heard through its cabin and then the room.
    Vehicle
};

enum class BusControl
{
    StreetGain,

    // Cut-offs are in Hz.
    StreetCutoff,
    VehicleCutoff,

    EarlyReflection,
    LateReflection,

    // The user's setting, 0 to 1.
    CityVolume
};

struct StereoSample
{
    float left = 0.f;
    float right = 0.f;
};

struct StereoSpan
{
    eacp::Span<float> left;
    eacp::Span<float> right;
};

// Second order, 12 dB per octave.
class LowPass
{
public:
    // The resonance is the gain at the cut-off, in decibels.
    LowPass(double sampleRateToUse, double cutoffHz, double resonanceDecibels);

    void setCutoff(double cutoffHz) noexcept;
    StereoSample process(StereoSample input) noexcept;

private:
    struct Channel
    {
        double input1 = 0.0;
        double input2 = 0.0;
        double output1 = 0.0;
        double output2 = 0.0;
    };

    float processChannel(Channel& channel, float input) const noexcept;

    double sampleRate;
    double resonance;
    double currentCutoff = 0.0;

    double inputGain = 1.0;
    double outputGain1 = 0.0;
    double outputGain2 = 0.0;
    Channel left;
    Channel right;
};

struct ReflectionSettings
{
    double delaySeconds = 0.0;
    float pan = 0.f;
    float feedback = 0.f;
    double cutoffHz = 0.0;
};

// An echo that repeats, duller and quieter each time.
class Reflection
{
public:
    Reflection(const ReflectionSettings& settings, double sampleRate);

    StereoSample process(StereoSample input) noexcept;

private:
    StereoSample panned(StereoSample input) const noexcept;

    eacp::Vector<StereoSample> delayLine;
    int position = 0;
    LowPass damping;
    float feedback;
    float pan;
    float leftPanGain;
    float rightPanGain;
};

// Turns loud passages down and everything up. Late by latencySeconds, so that it
// is turned down before a peak arrives. After the output gain nothing exceeds 1.
class Limiter
{
public:
    static constexpr auto latencySeconds = 0.006;

    explicit Limiter(double sampleRate);

    StereoSample process(StereoSample input) noexcept;

private:
    void follow(float level) noexcept;

    eacp::Vector<StereoSample> lookAhead;
    int position = 0;

    float threshold;
    float makeUpGain;

    // In decibels, and per sample. The reduction reaches its target before the
    // sample that asked for it leaves the look-ahead.
    float reduction = 0.f;
    float targetReduction = 0.f;
    float attackStep = 0.f;
    float releaseStep;
    int holdSamplesLeft = 0;
};

// Moves in a straight line.
struct LinearRamp
{
    void start(double newTarget, int numSamples) noexcept;
    void advance() noexcept;

    double current = 0.0;
    double target = 0.0;
    double step = 0.0;
    int samplesLeft = 0;
};

// Everything between the voices and the output. Audio thread only, except for
// the constructor: nothing else here allocates or locks.
class CityBuses
{
public:
    static constexpr auto numControls = (int) BusControl::CityVolume + 1;

    explicit CityBuses(double sampleRateToUse);

    void glideTo(BusControl control, float target) noexcept;
    void setHeld(bool held) noexcept;
    void setMuted(bool muted) noexcept;

    // True once a mute has faded out. The city then stands still, and its inputs
    // are not read.
    bool isAsleep() const noexcept { return samplesUntilAsleep == 0; }

    // Clears the inputs for a block no longer than the one asked for, and returns
    // its length. Falling asleep always happens between two blocks.
    int beginBlock(int numSamplesWanted) noexcept;

    // Where voices add their sound. Never Bus::Direct.
    StereoSpan getInput(Bus bus) noexcept;

    // Adds to what the buffers hold, for the length beginBlock() returned.
    void addTo(StereoSpan output) noexcept;

private:
    static constexpr auto maxBlockSize = 256;
    static constexpr auto numInputs = (int) Bus::Vehicle;

    struct Input
    {
        eacp::Array<float, maxBlockSize> left;
        eacp::Array<float, maxBlockSize> right;
    };

    StereoSample readInput(Bus bus, int index) const noexcept;
    float valueOf(BusControl control) const noexcept;
    int samplesIn(double seconds) const noexcept;
    void advance() noexcept;
    StereoSample mixSample(int index) noexcept;

    double sampleRate;
    int blockSize = 0;
    eacp::Array<Input, numInputs> inputs;
    eacp::Array<Glide, numControls> controls;

    LowPass streetFilter;
    LowPass vehicleFilter;
    Reflection early;
    Reflection late;
    Limiter limiter;

    Glide dryGain;
    Glide reflectionReturn;
    int reflectionWaitSamples = 0;
    LinearRamp master;

    // Empty while the city is on.
    std::optional<int> samplesUntilAsleep;
};
} // namespace blendiny::Sound
