#include "Voice.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace blendiny::Sound
{
namespace
{
constexpr auto clicklessTimeConstantSeconds = 0.005;
constexpr auto panTimeConstantSeconds = 0.087;
constexpr auto speedTimeConstantSeconds = 0.092;
constexpr auto inaudibleGain = 0.0001f;

float finiteOrZero(float value) noexcept
{
    return std::isfinite(value) ? value : 0.f;
}

float nonNegative(float value) noexcept
{
    return std::max(0.f, finiteOrZero(value));
}

float limitedPan(float value) noexcept
{
    return std::clamp(finiteOrZero(value), -1.f, 1.f);
}

bool isPlayable(const Clip& clip, double deviceSampleRate) noexcept
{
    return !clip.samples.empty() && clip.sampleRate > 0 && deviceSampleRate > 0.0;
}
} // namespace

void Voice::start(const Clip& clipToPlay,
                  double deviceSampleRate,
                  const VoiceSettings& settings) noexcept
{
    stop();

    if (!isPlayable(clipToPlay, deviceSampleRate))
        return;

    clip = &clipToPlay;
    sampleRate = deviceSampleRate;
    looping = settings.looping;
    stepAtNormalSpeed = clip->sampleRate / sampleRate;
    position = (double) nonNegative(settings.offsetSeconds) * clip->sampleRate;
    lengthLeft = std::numeric_limits<double>::max();
    delaySamplesLeft =
        (int) std::lround(nonNegative(settings.delaySeconds) * sampleRate);

    if (settings.durationSeconds)
        lengthLeft =
            std::round(nonNegative(*settings.durationSeconds) * clip->sampleRate);

    fadeSamplesLeft = 0;
    fadeGain = 1.0;
    fadeStep = 0.0;

    gain.jumpTo(nonNegative(settings.gain));
    pan.jumpTo(limitedPan(settings.pan));
    speed.jumpTo(nonNegative(settings.speed));
    updatePanGains();

    wrapOrStop();
}

void Voice::stop() noexcept
{
    clip = nullptr;
}

void Voice::fadeOut(float seconds) noexcept
{
    fadeSamplesLeft = (int) std::lround(nonNegative(seconds) * sampleRate);

    if (fadeSamplesLeft > 0)
        fadeStep = fadeGain / fadeSamplesLeft;
    else
        stop();
}

void Voice::cutAfter(float seconds) noexcept
{
    auto samplesToCut = (int) std::lround(nonNegative(seconds) * sampleRate);

    if (samplesToCut == 0)
        stop();
    else if (fadeSamplesLeft == 0 || samplesToCut < fadeSamplesLeft)
        fadeSamplesLeft = samplesToCut;
}

void Voice::setGain(float newGain) noexcept
{
    gain.moveTo(nonNegative(newGain),
                glideFraction(clicklessTimeConstantSeconds, sampleRate));
}

void Voice::setPan(float newPan) noexcept
{
    pan.moveTo(limitedPan(newPan),
               glideFraction(clicklessTimeConstantSeconds, sampleRate));
}

void Voice::setSpeed(float newSpeed) noexcept
{
    speed.moveTo(nonNegative(newSpeed),
                 glideFraction(clicklessTimeConstantSeconds, sampleRate));
}

void Voice::glideTo(const VoiceTargets& targets) noexcept
{
    auto newGain = nonNegative(targets.gain);
    gain.moveTo(newGain, glideFraction(targets.gainTimeConstantSeconds, sampleRate));

    if (newGain <= inaudibleGain)
        return;

    if (targets.pan)
        pan.moveTo(limitedPan(*targets.pan),
                   glideFraction(panTimeConstantSeconds, sampleRate));

    if (targets.speed)
        speed.moveTo(nonNegative(*targets.speed),
                     glideFraction(speedTimeConstantSeconds, sampleRate));
}

void Voice::addTo(eacp::Span<float> left, eacp::Span<float> right) noexcept
{
    assert(left.size() == right.size());

    for (auto index = 0; index < left.size() && isPlaying(); ++index)
    {
        advanceGlides();

        if (delaySamplesLeft > 0)
        {
            --delaySamplesLeft;
        }
        else
        {
            addSample(left[index], right[index]);
            advancePosition();
        }

        advanceFade();
    }
}

void Voice::addSample(float& left, float& right) const noexcept
{
    auto sample = readClip() * (float) (gain.current * fadeGain);
    left += sample * leftPanGain;
    right += sample * rightPanGain;
}

void Voice::advanceGlides() noexcept
{
    gain.advance();
    speed.advance();

    if (pan.isMoving())
    {
        pan.advance();
        updatePanGains();
    }
}

void Voice::advanceFade() noexcept
{
    if (fadeSamplesLeft == 0)
        return;

    fadeGain -= fadeStep;
    --fadeSamplesLeft;

    if (fadeSamplesLeft == 0)
        stop();
}

void Voice::updatePanGains() noexcept
{
    auto angle = ((float) pan.current + 1.f) * eacp::Maths::pi / 4.f;
    leftPanGain = std::cos(angle);
    rightPanGain = std::sin(angle);
}

void Voice::advancePosition() noexcept
{
    auto step = stepAtNormalSpeed * speed.current;
    position += step;
    lengthLeft -= step;
    wrapOrStop();
}

void Voice::wrapOrStop() noexcept
{
    if (lengthLeft <= 0.0)
    {
        stop();
        return;
    }

    auto length = (double) clip->samples.size();

    if (position < length)
        return;

    if (looping)
        position = std::fmod(position, length);
    else
        stop();
}

float Voice::readClip() const noexcept
{
    const auto* samples = clip->samples.data();
    auto index = (int) position;
    auto nextIndex = index + 1;
    auto afterLast = looping ? samples[0] : 0.f;
    auto next = nextIndex < clip->samples.size() ? samples[nextIndex] : afterLast;

    return std::lerp(samples[index], next, (float) (position - index));
}
} // namespace blendiny::Sound
