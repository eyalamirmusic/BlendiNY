#pragma once

#include "Clip.h"
#include "Glide.h"

#include <optional>

namespace blendiny::Sound
{
struct VoiceSettings
{
    float gain = 1.f;

    // -1 is left, 1 is right.
    float pan = 0.f;

    // 1 plays the clip at its own pitch, 2 an octave up.
    float speed = 1.f;

    bool looping = false;
    float delaySeconds = 0.f;

    // Where in the clip to start, in the clip's own time.
    float offsetSeconds = 0.f;

    // How much of the clip to play, in the clip's own time. All of it if empty.
    std::optional<float> durationSeconds {};
};

struct VoiceTargets
{
    bool operator==(const VoiceTargets&) const = default;

    float gain = 0.f;

    // Left alone if empty, or if the gain is too low to hear them move.
    std::optional<float> pan {};
    std::optional<float> speed {};

    // How long the gain takes to cover 63.2% of the way.
    float gainTimeConstantSeconds = 0.103f;
};

// Plays one clip at a time. Audio thread only: nothing here allocates or locks.
class Voice
{
public:
    // Views the clip, which must stay alive and unchanged while isPlaying().
    void start(const Clip& clipToPlay,
               double deviceSampleRate,
               const VoiceSettings& settings = {}) noexcept;

    void start(const Clip&&, double, const VoiceSettings& = {}) = delete;

    // Cuts at once and lets go of the clip.
    void stop() noexcept;

    // Fades to silence in a straight line, then stops.
    void fadeOut(float seconds) noexcept;

    // Plays on unchanged, then cuts, unless the sound ends before that.
    void cutAfter(float seconds) noexcept;

    // While playing, these move fast, but without a click.
    void setGain(float newGain) noexcept;
    void setPan(float newPan) noexcept;
    void setSpeed(float newSpeed) noexcept;

    // Moves slowly. A value already on its way to its target keeps its pace.
    void glideTo(const VoiceTargets& targets) noexcept;

    // True during the delay as well.
    bool isPlaying() const noexcept { return clip != nullptr; }

    // Adds to what the buffers hold. Both must have the same length.
    void addTo(eacp::Span<float> left, eacp::Span<float> right) noexcept;

private:
    void addSample(float& left, float& right) const noexcept;
    void advanceGlides() noexcept;
    void advanceFade() noexcept;
    void updatePanGains() noexcept;
    void advancePosition() noexcept;
    void wrapOrStop() noexcept;
    float readClip() const noexcept;

    const Clip* clip = nullptr;
    bool looping = false;
    int delaySamplesLeft = 0;

    // In the clip's samples.
    double position = 0.0;
    double stepAtNormalSpeed = 1.0;
    double lengthLeft = 0.0;

    // Zero samples left means no fade or cut is coming.
    int fadeSamplesLeft = 0;
    double fadeGain = 1.0;
    double fadeStep = 0.0;

    double sampleRate = 0.0;
    Glide gain;
    Glide pan;
    Glide speed;
    float leftPanGain = 0.f;
    float rightPanGain = 0.f;
};
} // namespace blendiny::Sound
