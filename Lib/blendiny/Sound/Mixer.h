#pragma once

#include "Buses.h"
#include "MessageQueue.h"
#include "Voice.h"

#include <memory>
#include <variant>

namespace blendiny::Sound
{
// A clip inside a bank can share the bank's ownership: ClipPtr {bank, &bank->hum}.
using ClipPtr = std::shared_ptr<const Clip>;

// Names one started sound, never a later one that reuses its voice.
struct VoiceHandle
{
    bool isValid() const noexcept { return slot >= 0; }

    int slot = -1;
    std::uint32_t generation = 0;
};

namespace MixerCommands
{
struct Start
{
    int slot = 0;
    std::uint32_t generation = 0;
    const Clip* clip = nullptr;
    VoiceSettings settings;
    Bus bus = Bus::Direct;
};

struct SetTargets
{
    int slot = 0;
    VoiceTargets targets;
};

struct Stop
{
    int slot = 0;
    float fadeSeconds = 0.f;
};

struct GlideBus
{
    BusControl control = BusControl::CityVolume;
    float target = 0.f;
};

struct SetHeld
{
    bool held = false;
};

struct SetMuted
{
    bool muted = false;
};

using Any = std::variant<Start, SetTargets, Stop, GlideBus, SetHeld, SetMuted>;
} // namespace MixerCommands

// process() belongs to the audio thread, everything else to the main thread. The
// audio thread must be done with a mixer before it is destroyed.
class Mixer
{
public:
    static constexpr auto maxLoops = 48;
    static constexpr auto maxOneShots = 24;

    explicit Mixer(double deviceSampleRateToUse);

    // Keeps the clip alive until its voice is reused or the mixer is destroyed.
    // The handle is invalid, and nothing plays, when all voices of the kind are
    // busy, the queue is full, a one-shot is too quiet to hear or its bus is muted.
    VoiceHandle start(ClipPtr clip,
                      const VoiceSettings& settings = {},
                      Bus bus = Bus::Direct);

    // False, and nothing changes, if the sound is over or the queue is full.
    bool setTargets(VoiceHandle handle, const VoiceTargets& targets);

    // Works with a full queue too. The handle is stale from here on.
    void stop(VoiceHandle handle, float fadeSeconds = 0.f);

    // Stops every one-shot, except those on Bus::Direct.
    void stopCityOneShots(float fadeSeconds = 0.f);

    // False, and nothing changes, if the queue is full.
    bool glideBus(BusControl control, float target);

    // For menus: turns the city down, lets its one-shots end and its loops fade
    // out. Send the loops new targets after the hold. False, and nothing changes,
    // if the queue is full.
    bool setHeld(bool held);

    // Silences the city, stops its one-shots and then freezes its loops at zero
    // gain. Send the loops new targets after unmuting. False, and nothing changes,
    // if the queue is full.
    bool setMuted(bool muted);

    // Turns false on stop(), or once process() has reached the sound's end.
    bool isPlaying(VoiceHandle handle) const noexcept;

    // Replaces what the buffers hold. Both must have the same length.
    void process(eacp::Span<float> left, eacp::Span<float> right) noexcept;

private:
    static constexpr auto numVoices = maxLoops + maxOneShots;
    static constexpr auto queueCapacity = 1024;

    // A voice that ends by itself can be reused while its stop still waits, so
    // two stops per voice can wait at once.
    static constexpr auto placesKeptForStops = 2 * numVoices;

    struct MainThreadSlot
    {
        ClipPtr clip;
        std::uint32_t generation = 0;
        Bus bus = Bus::Direct;
        bool stopping = false;
        std::optional<VoiceTargets> lastTargets;
    };

    struct AudioThreadSlot
    {
        Voice voice;
        std::uint32_t generation = 0;
        Bus bus = Bus::Direct;
    };

    static constexpr bool isLoopSlot(int slot) noexcept { return slot < maxLoops; }

    bool isFree(int slot) const noexcept;
    int findFreeSlot(bool looping) const noexcept;
    void forgetCityVoices();

    void apply(const MixerCommands::Start& command) noexcept;
    void apply(const MixerCommands::SetTargets& command) noexcept;
    void apply(const MixerCommands::Stop& command) noexcept;
    void apply(const MixerCommands::GlideBus& command) noexcept;
    void apply(const MixerCommands::SetHeld& command) noexcept;
    void apply(const MixerCommands::SetMuted& command) noexcept;

    void quietCityVoices(float loopTimeConstantSeconds,
                         float oneShotSeconds) noexcept;
    bool isAsleep(const AudioThreadSlot& slot) const noexcept;
    void addBlock(StereoSpan output) noexcept;
    void publishFinishedVoices() noexcept;

    double deviceSampleRate;
    CityBuses buses;
    eacp::Array<std::optional<float>, CityBuses::numControls> lastBusTargets;
    bool isHeld = false;
    bool isMuted = false;
    eacp::Array<MainThreadSlot, numVoices> mainThreadSlots;
    eacp::Array<AudioThreadSlot, numVoices> audioThreadSlots;
    eacp::Array<std::atomic<std::uint32_t>, numVoices> finishedGenerations;
    MessageQueue<MixerCommands::Any, queueCapacity> commands;
};
} // namespace blendiny::Sound
