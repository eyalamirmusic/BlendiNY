#include "Buses.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

namespace blendiny::Sound
{
namespace
{
constexpr auto defaultResonanceDecibels = 1.0;
constexpr auto vehicleResonanceDecibels = -3.0;
constexpr auto lowestCutoffHz = 1.0;
constexpr auto highestCutoffPerSampleRate = 0.49;

constexpr auto earlyReflection = ReflectionSettings {
    .delaySeconds = 0.041, .pan = -0.57f, .feedback = 0.29f, .cutoffHz = 3310.0};
constexpr auto lateReflection = ReflectionSettings {
    .delaySeconds = 0.093, .pan = 0.61f, .feedback = 0.421f, .cutoffHz = 1897.0};

constexpr auto masterGain = 0.68;
constexpr auto outputGain = 0.876f;

constexpr auto heldGain = 0.294f;
constexpr auto holdTimeConstantSeconds = 0.068;
constexpr auto resumeTimeConstantSeconds = 0.16;

constexpr auto muteFadeSeconds = 0.022;
constexpr auto muteToSleepSeconds = 0.049;
constexpr auto unmuteFadeSeconds = 0.168;
constexpr auto reflectionWaitSeconds = 0.162;
constexpr auto reflectionReturnTimeConstantSeconds = 0.138;

namespace LimiterSettings
{
constexpr auto thresholdDecibels = -9.f;
constexpr auto kneeDecibels = 4.f;
constexpr auto ratio = 8.f;
constexpr auto secondsToRelease10Decibels = 0.142;
constexpr auto makeUpShare = 0.6f;

// Leaves 0.99 after the output gain.
constexpr auto highestOutputDecibels = 1.06f;

constexpr float curveReductionAt(float levelDecibels) noexcept
{
    constexpr auto slope = 1.f - 1.f / ratio;
    auto over = levelDecibels - thresholdDecibels;

    if (over <= 0.f)
        return 0.f;

    if (over < kneeDecibels)
        return slope * over * over / (2.f * kneeDecibels);

    return slope * (over - 0.5f * kneeDecibels);
}

constexpr auto makeUpDecibels = makeUpShare * curveReductionAt(0.f);

constexpr float reductionAt(float levelDecibels) noexcept
{
    return std::max(curveReductionAt(levelDecibels),
                    levelDecibels + makeUpDecibels - highestOutputDecibels);
}
} // namespace LimiterSettings

struct ControlSettings
{
    float initial = 0.f;
    double timeConstantSeconds = 0.0;
};

constexpr ControlSettings settingsOf(BusControl control) noexcept
{
    switch (control)
    {
        case BusControl::StreetGain:
            return {0.f, 0.124};
        case BusControl::StreetCutoff:
            return {6800.f, 0.113};
        case BusControl::VehicleCutoff:
            return {7210.f, 0.081};
        case BusControl::EarlyReflection:
            return {0.f, 0.132};
        case BusControl::LateReflection:
            return {0.f, 0.154};
        case BusControl::CityVolume:
            return {1.f, 0.022};
    }

    return {};
}

// Subnormal numbers would make a decaying echo slow to compute.
double withoutSubnormals(double value) noexcept
{
    constexpr auto inaudible = 1.e-20;
    return std::abs(value) < inaudible ? 0.0 : value;
}

StereoSample operator+(StereoSample a, StereoSample b) noexcept
{
    return {a.left + b.left, a.right + b.right};
}

StereoSample operator*(StereoSample sample, float gain) noexcept
{
    return {sample.left * gain, sample.right * gain};
}

float toDecibels(float gain) noexcept
{
    return 20.f * std::log10(gain);
}

float fromDecibels(float decibels) noexcept
{
    return std::exp(decibels * (std::numbers::ln10_v<float> / 20.f));
}

int wholeSamples(double seconds, double sampleRate) noexcept
{
    return std::max(1, (int) std::lround(seconds * sampleRate));
}

void moveOn(int& position, int length) noexcept
{
    ++position;

    if (position == length)
        position = 0;
}
} // namespace

LowPass::LowPass(double sampleRateToUse, double cutoffHz, double resonanceDecibels)
    : sampleRate(sampleRateToUse)
    , resonance(std::pow(10.0, resonanceDecibels / 20.0))
{
    setCutoff(cutoffHz);
}

void LowPass::setCutoff(double cutoffHz) noexcept
{
    if (cutoffHz == currentCutoff)
        return;

    currentCutoff = cutoffHz;

    auto highest = highestCutoffPerSampleRate * sampleRate;
    auto audible = std::max(lowestCutoffHz, std::min(cutoffHz, highest));
    auto angle = 2.0 * std::numbers::pi * audible / sampleRate;
    auto cosine = std::cos(angle);
    auto width = std::sin(angle) / (2.0 * resonance);
    auto scale = 1.0 / (1.0 + width);

    inputGain = 0.5 * (1.0 - cosine) * scale;
    outputGain1 = 2.0 * cosine * scale;
    outputGain2 = (width - 1.0) * scale;
}

StereoSample LowPass::process(StereoSample input) noexcept
{
    return {processChannel(left, input.left), processChannel(right, input.right)};
}

float LowPass::processChannel(Channel& channel, float input) const noexcept
{
    auto output = inputGain * (input + 2.0 * channel.input1 + channel.input2)
                  + outputGain1 * channel.output1 + outputGain2 * channel.output2;
    output = withoutSubnormals(output);

    channel.input2 = channel.input1;
    channel.input1 = input;
    channel.output2 = channel.output1;
    channel.output1 = output;
    return (float) output;
}

Reflection::Reflection(const ReflectionSettings& settings, double sampleRate)
    : delayLine(wholeSamples(settings.delaySeconds, sampleRate))
    , damping(sampleRate, settings.cutoffHz, defaultResonanceDecibels)
    , feedback(settings.feedback)
    , pan(settings.pan)
{
    auto angle = (pan <= 0.f ? pan + 1.f : pan) * eacp::Maths::halfPi;
    leftPanGain = std::cos(angle);
    rightPanGain = std::sin(angle);
}

StereoSample Reflection::process(StereoSample input) noexcept
{
    auto& delayed = delayLine[position];
    auto echo = damping.process(delayed);
    delayed = input + echo * feedback;
    moveOn(position, delayLine.size());

    return panned(echo);
}

StereoSample Reflection::panned(StereoSample input) const noexcept
{
    if (pan <= 0.f)
        return {input.left + input.right * leftPanGain, input.right * rightPanGain};

    return {input.left * leftPanGain, input.right + input.left * rightPanGain};
}

Limiter::Limiter(double sampleRate)
    : lookAhead(wholeSamples(latencySeconds, sampleRate))
    , threshold(fromDecibels(LimiterSettings::thresholdDecibels))
    , makeUpGain(fromDecibels(LimiterSettings::makeUpDecibels))
{
    auto releaseSamples = LimiterSettings::secondsToRelease10Decibels * sampleRate;
    releaseStep = (float) (10.0 / releaseSamples);
}

StereoSample Limiter::process(StereoSample input) noexcept
{
    follow(std::max(std::abs(input.left), std::abs(input.right)));

    auto output = lookAhead[position];
    lookAhead[position] = input;
    moveOn(position, lookAhead.size());

    if (reduction == 0.f)
        return output * makeUpGain;

    return output * (makeUpGain * fromDecibels(-reduction));
}

void Limiter::follow(float level) noexcept
{
    auto length = lookAhead.size();
    auto wanted =
        level > threshold ? LimiterSettings::reductionAt(toDecibels(level)) : 0.f;

    if (wanted > targetReduction)
    {
        targetReduction = wanted;
        attackStep = std::max(attackStep, (wanted - reduction) / (float) length);
    }

    auto lowestWhenHeard = targetReduction - releaseStep * (float) length;

    if (wanted > 0.f && wanted >= lowestWhenHeard)
        holdSamplesLeft = length + 1;

    if (reduction < targetReduction)
    {
        reduction = std::min(targetReduction, reduction + attackStep);
    }
    else if (holdSamplesLeft == 0)
    {
        reduction = std::max(0.f, reduction - releaseStep);
        targetReduction = reduction;
        attackStep = 0.f;
    }

    if (holdSamplesLeft > 0)
        --holdSamplesLeft;
}

void LinearRamp::start(double newTarget, int numSamples) noexcept
{
    target = newTarget;
    samplesLeft = numSamples;
    step = (target - current) / numSamples;
}

void LinearRamp::advance() noexcept
{
    if (samplesLeft == 0)
        return;

    --samplesLeft;
    current = samplesLeft == 0 ? target : current + step;
}

CityBuses::CityBuses(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , streetFilter(sampleRate,
                   settingsOf(BusControl::StreetCutoff).initial,
                   defaultResonanceDecibels)
    , vehicleFilter(sampleRate,
                    settingsOf(BusControl::VehicleCutoff).initial,
                    vehicleResonanceDecibels)
    , early(earlyReflection, sampleRate)
    , late(lateReflection, sampleRate)
    , limiter(sampleRate)
{
    for (auto index = 0; index < numControls; ++index)
        controls[index].jumpTo(settingsOf((BusControl) index).initial);

    dryGain.jumpTo(1.f);
    reflectionReturn.jumpTo(1.f);
    master.current = masterGain;
}

void CityBuses::glideTo(BusControl control, float target) noexcept
{
    if (!std::isfinite(target))
        return;

    auto limited = std::max(0.f, target);

    if (control == BusControl::CityVolume)
        limited = std::min(limited, 1.f);

    auto timeConstant = settingsOf(control).timeConstantSeconds;
    controls[(int) control].moveTo(limited, glideFraction(timeConstant, sampleRate));
}

void CityBuses::setHeld(bool held) noexcept
{
    auto timeConstant = held ? holdTimeConstantSeconds : resumeTimeConstantSeconds;
    dryGain.moveTo(held ? heldGain : 1.f, glideFraction(timeConstant, sampleRate));
}

void CityBuses::setMuted(bool muted) noexcept
{
    if (muted)
    {
        master.start(0.0, samplesIn(muteFadeSeconds));
        samplesUntilAsleep = samplesIn(muteToSleepSeconds);
        return;
    }

    samplesUntilAsleep.reset();
    master.start(masterGain, samplesIn(unmuteFadeSeconds));
    reflectionWaitSamples = samplesIn(reflectionWaitSeconds);
    reflectionReturn.jumpTo(0.f);
    reflectionReturn.moveTo(
        1.f, glideFraction(reflectionReturnTimeConstantSeconds, sampleRate));
}

int CityBuses::beginBlock(int numSamplesWanted) noexcept
{
    blockSize = std::min(numSamplesWanted, maxBlockSize);

    if (isAsleep())
        return blockSize;

    if (samplesUntilAsleep)
        blockSize = std::min(blockSize, *samplesUntilAsleep);

    for (auto& input: inputs)
    {
        std::fill_n(input.left.begin(), blockSize, 0.f);
        std::fill_n(input.right.begin(), blockSize, 0.f);
    }

    return blockSize;
}

StereoSpan CityBuses::getInput(Bus bus) noexcept
{
    assert(bus != Bus::Direct);
    auto& input = inputs[(int) bus - 1];
    return {{input.left.data(), blockSize}, {input.right.data(), blockSize}};
}

StereoSample CityBuses::readInput(Bus bus, int index) const noexcept
{
    const auto& input = inputs[(int) bus - 1];
    return {input.left[index], input.right[index]};
}

void CityBuses::addTo(StereoSpan output) noexcept
{
    assert(output.left.size() == blockSize && output.right.size() == blockSize);

    if (isAsleep())
        return;

    for (auto index = 0; index < blockSize; ++index)
    {
        advance();
        auto mixed = mixSample(index);
        output.left[index] += mixed.left;
        output.right[index] += mixed.right;
    }

    if (samplesUntilAsleep)
        *samplesUntilAsleep -= blockSize;
}

void CityBuses::advance() noexcept
{
    for (auto& control: controls)
        control.advance();

    dryGain.advance();
    master.advance();

    if (reflectionWaitSamples > 0)
        --reflectionWaitSamples;
    else
        reflectionReturn.advance();

    streetFilter.setCutoff(valueOf(BusControl::StreetCutoff));
    vehicleFilter.setCutoff(valueOf(BusControl::VehicleCutoff));
}

StereoSample CityBuses::mixSample(int index) noexcept
{
    auto street = streetFilter.process(readInput(Bus::Street, index)
                                       * valueOf(BusControl::StreetGain));
    auto room = readInput(Bus::Room, index)
                + vehicleFilter.process(readInput(Bus::Vehicle, index));

    auto reflections = early.process(room) * valueOf(BusControl::EarlyReflection)
                       + late.process(room) * valueOf(BusControl::LateReflection);

    auto dry = readInput(Bus::Dry, index) + room + street
               + reflections * (float) reflectionReturn.current;

    auto limited = limiter.process(dry * (float) (dryGain.current * master.current));
    return limited * (outputGain * valueOf(BusControl::CityVolume));
}

float CityBuses::valueOf(BusControl control) const noexcept
{
    return (float) controls[(int) control].current;
}

int CityBuses::samplesIn(double seconds) const noexcept
{
    return wholeSamples(seconds, sampleRate);
}
} // namespace blendiny::Sound
