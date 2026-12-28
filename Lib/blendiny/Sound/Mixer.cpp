#include "Mixer.h"

#include <algorithm>
#include <cassert>
#include <type_traits>
#include <utility>

namespace blendiny::Sound
{
namespace
{
constexpr auto quietestOneShotGain = 0.001f;
constexpr auto holdLoopTimeConstantSeconds = 0.038f;
constexpr auto holdOneShotSeconds = 0.117f;
constexpr auto muteLoopTimeConstantSeconds = 0.005f;
constexpr auto muteOneShotSeconds = 0.026f;

bool isWorthPlaying(const VoiceSettings& settings) noexcept
{
    return settings.looping || settings.gain >= quietestOneShotGain;
}
} // namespace

static_assert(std::is_trivially_copyable_v<MixerCommands::Any>);
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

Mixer::Mixer(double deviceSampleRateToUse)
    : deviceSampleRate(deviceSampleRateToUse)
    , buses(deviceSampleRateToUse)
{
}

VoiceHandle Mixer::start(ClipPtr clip, const VoiceSettings& settings, Bus bus)
{
    if (clip == nullptr || !isWorthPlaying(settings))
        return {};

    if (isMuted && bus != Bus::Direct && !settings.looping)
        return {};

    auto index = findFreeSlot(settings.looping);

    if (index < 0)
        return {};

    auto& slot = mainThreadSlots[index];
    auto generation = slot.generation + 1;
    auto command =
        MixerCommands::Start {index, generation, clip.get(), settings, bus};

    if (!commands.tryPush(command, placesKeptForStops))
        return {};

    slot = {.clip = std::move(clip),
            .generation = generation,
            .bus = bus,
            .stopping = false,
            .lastTargets = std::nullopt};
    return {index, generation};
}

bool Mixer::setTargets(VoiceHandle handle, const VoiceTargets& targets)
{
    if (!isPlaying(handle))
        return false;

    auto& slot = mainThreadSlots[handle.slot];

    if (slot.lastTargets == targets)
        return true;

    auto command = MixerCommands::SetTargets {handle.slot, targets};

    if (!commands.tryPush(command, placesKeptForStops))
        return false;

    slot.lastTargets = targets;
    return true;
}

void Mixer::stop(VoiceHandle handle, float fadeSeconds)
{
    if (!isPlaying(handle))
        return;

    mainThreadSlots[handle.slot].stopping = true;

    [[maybe_unused]] auto sent =
        commands.tryPush(MixerCommands::Stop {handle.slot, fadeSeconds});
    assert(sent);
}

void Mixer::stopCityOneShots(float fadeSeconds)
{
    for (auto index = maxLoops; index < numVoices; ++index)
        if (mainThreadSlots[index].bus != Bus::Direct)
            stop({index, mainThreadSlots[index].generation}, fadeSeconds);
}

bool Mixer::glideBus(BusControl control, float target)
{
    auto& lastTarget = lastBusTargets[(int) control];

    if (lastTarget == target)
        return true;

    if (!commands.tryPush(MixerCommands::GlideBus {control, target},
                          placesKeptForStops))
        return false;

    lastTarget = target;
    return true;
}

bool Mixer::setHeld(bool held)
{
    if (held == isHeld)
        return true;

    if (!commands.tryPush(MixerCommands::SetHeld {held}, placesKeptForStops))
        return false;

    isHeld = held;

    if (held)
        forgetCityVoices();

    return true;
}

bool Mixer::setMuted(bool muted)
{
    if (muted == isMuted)
        return true;

    if (!commands.tryPush(MixerCommands::SetMuted {muted}, placesKeptForStops))
        return false;

    isMuted = muted;

    if (muted)
        forgetCityVoices();

    return true;
}

void Mixer::forgetCityVoices()
{
    for (auto index = 0; index < numVoices; ++index)
    {
        auto& slot = mainThreadSlots[index];

        if (slot.bus == Bus::Direct)
            continue;

        slot.lastTargets.reset();
        slot.stopping |= !isLoopSlot(index);
    }
}

bool Mixer::isPlaying(VoiceHandle handle) const noexcept
{
    if (!handle.isValid() || isFree(handle.slot))
        return false;

    const auto& slot = mainThreadSlots[handle.slot];
    return slot.generation == handle.generation && !slot.stopping;
}

bool Mixer::isFree(int slot) const noexcept
{
    auto finished = finishedGenerations[slot].load(std::memory_order_acquire);
    return finished == mainThreadSlots[slot].generation;
}

int Mixer::findFreeSlot(bool looping) const noexcept
{
    auto first = looping ? 0 : maxLoops;
    auto end = looping ? maxLoops : numVoices;

    for (auto slot = first; slot < end; ++slot)
        if (isFree(slot))
            return slot;

    return -1;
}

void Mixer::process(eacp::Span<float> left, eacp::Span<float> right) noexcept
{
    while (auto command = commands.tryPop())
        std::visit([this](const auto& received) { apply(received); }, *command);

    std::fill(left.begin(), left.end(), 0.f);
    std::fill(right.begin(), right.end(), 0.f);

    for (auto position = 0; position < left.size();)
    {
        auto blockSize = buses.beginBlock(left.size() - position);
        addBlock(
            {left.subspan(position, blockSize), right.subspan(position, blockSize)});
        position += blockSize;
    }

    publishFinishedVoices();
}

void Mixer::addBlock(StereoSpan output) noexcept
{
    for (auto& slot: audioThreadSlots)
    {
        if (!slot.voice.isPlaying() || isAsleep(slot))
            continue;

        auto target = slot.bus == Bus::Direct ? output : buses.getInput(slot.bus);
        slot.voice.addTo(target.left, target.right);
    }

    buses.addTo(output);
}

void Mixer::publishFinishedVoices() noexcept
{
    for (auto index = 0; index < numVoices; ++index)
        if (!audioThreadSlots[index].voice.isPlaying())
            finishedGenerations[index].store(audioThreadSlots[index].generation,
                                             std::memory_order_release);
}

bool Mixer::isAsleep(const AudioThreadSlot& slot) const noexcept
{
    return slot.bus != Bus::Direct && buses.isAsleep();
}

void Mixer::apply(const MixerCommands::Start& command) noexcept
{
    auto& slot = audioThreadSlots[command.slot];
    slot.generation = command.generation;
    slot.bus = command.bus;
    slot.voice.start(*command.clip, deviceSampleRate, command.settings);
}

void Mixer::apply(const MixerCommands::SetTargets& command) noexcept
{
    audioThreadSlots[command.slot].voice.glideTo(command.targets);
}

void Mixer::apply(const MixerCommands::Stop& command) noexcept
{
    auto& slot = audioThreadSlots[command.slot];

    if (isAsleep(slot))
        slot.voice.stop();
    else
        slot.voice.fadeOut(command.fadeSeconds);
}

void Mixer::apply(const MixerCommands::GlideBus& command) noexcept
{
    buses.glideTo(command.control, command.target);
}

void Mixer::apply(const MixerCommands::SetHeld& command) noexcept
{
    buses.setHeld(command.held);

    if (command.held)
        quietCityVoices(holdLoopTimeConstantSeconds, holdOneShotSeconds);
}

void Mixer::apply(const MixerCommands::SetMuted& command) noexcept
{
    buses.setMuted(command.muted);

    if (command.muted)
        quietCityVoices(muteLoopTimeConstantSeconds, muteOneShotSeconds);
}

void Mixer::quietCityVoices(float loopTimeConstantSeconds,
                            float oneShotSeconds) noexcept
{
    auto silence = VoiceTargets {};
    silence.gainTimeConstantSeconds = loopTimeConstantSeconds;

    for (auto index = 0; index < numVoices; ++index)
    {
        auto& slot = audioThreadSlots[index];

        if (slot.bus == Bus::Direct || !slot.voice.isPlaying())
            continue;

        if (isLoopSlot(index))
            slot.voice.glideTo(silence);
        else
            slot.voice.cutAfter(oneShotSeconds);
    }
}
} // namespace blendiny::Sound
