#include "MixedScene.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace blendiny::SoundOutput
{
namespace
{
using Sound::Bus;

constexpr auto ticksPerSecond = 20;
constexpr auto sceneSeconds = 12;

constexpr int tickAt(double seconds)
{
    return (int) (seconds * ticksPerSecond + 0.5);
}

constexpr auto firstStep = tickAt(1.0);
constexpr auto ticksPerStep = tickAt(0.5);
constexpr auto carArrives = tickAt(2.0);
constexpr auto carLeaves = tickAt(7.0);
constexpr auto carHonks = tickAt(4.0);
constexpr auto doorChimes = tickAt(6.5);
constexpr auto menuOpens = tickAt(8.0);
constexpr auto menuClicks = tickAt(8.6);
constexpr auto menuCloses = tickAt(9.5);
constexpr auto firstBirdSings = tickAt(10.0);
constexpr auto secondBirdSings = tickAt(10.5);
constexpr auto mutes = tickAt(11.0);
constexpr auto clicksWhileMuted = tickAt(11.4);
constexpr auto end = tickAt(sceneSeconds);

struct Ambience
{
    std::string_view clip;
    float gain = 0.f;
    Bus bus = Bus::Street;
    Sound::VoiceHandle voice {};
};

class Scene
{
public:
    Scene(const ClipCatalogue& catalogueToUse, int sampleRate)
        : catalogue(catalogueToUse)
        , mixer(std::make_unique<Sound::Mixer>(sampleRate))
    {
        mixer->glideBus(Sound::BusControl::StreetGain, 1.f);
        mixer->glideBus(Sound::BusControl::EarlyReflection, 0.3f);
        mixer->glideBus(Sound::BusControl::LateReflection, 0.2f);

        for (auto& bed: beds)
            bed.voice = play(bed.clip, {.gain = bed.gain, .looping = true}, bed.bus);
    }

    void advanceTo(int tick)
    {
        walk(tick);
        driveCar(tick);

        if (tick == firstBirdSings)
            play("bird-1", {.gain = 0.4f, .pan = -0.7f}, Bus::Dry);

        if (tick == secondBirdSings)
            play("bird-2", {.gain = 0.4f, .pan = 0.7f}, Bus::Dry);

        if (tick == doorChimes)
            play("chime", {.gain = 0.5f}, Bus::Room);

        if (tick == menuOpens)
            mixer->setHeld(true);

        if (tick == menuClicks || tick == clicksWhileMuted)
            play("latch", {.gain = 0.5f}, Bus::Direct);

        if (tick == menuCloses)
            resumeCity();

        if (tick == mutes)
            mixer->setMuted(true);
    }

    void process(eacp::Span<float> left, eacp::Span<float> right)
    {
        mixer->process(left, right);
    }

private:
    Sound::VoiceHandle
        play(std::string_view name, const Sound::VoiceSettings& settings, Bus bus)
    {
        return mixer->start(findClip(catalogue, name), settings, bus);
    }

    void walk(int tick)
    {
        auto isInMenu = tick >= menuOpens && tick < menuCloses;

        if (tick < firstStep || tick >= mutes || isInMenu
            || (tick - firstStep) % ticksPerStep != 0)
            return;

        auto isLeftFoot = (tick - firstStep) / ticksPerStep % 2 == 0;
        play("step-concrete",
             {.gain = 0.6f, .pan = isLeftFoot ? -0.12f : 0.12f},
             Bus::Room);
    }

    void driveCar(int tick)
    {
        if (tick == carArrives)
            car = play(
                "drive", {.gain = 0.f, .pan = -1.f, .looping = true}, Bus::Street);

        if (tick == carHonks)
            play("horn", {.gain = 0.4f, .pan = positionOfCar(tick)}, Bus::Street);

        if (tick > carArrives && tick < carLeaves)
        {
            auto position = positionOfCar(tick);
            auto closeness = 1.f - std::abs(position);

            mixer->setTargets(car,
                              {.gain = closeness,
                               .pan = position,
                               .speed = 1.f - 0.08f * position});
        }

        if (tick == carLeaves)
            mixer->stop(car, 0.2f);
    }

    static float positionOfCar(int tick)
    {
        return 2.f * (float) (tick - carArrives) / (float) (carLeaves - carArrives)
               - 1.f;
    }

    void resumeCity()
    {
        mixer->setHeld(false);

        for (const auto& bed: beds)
            mixer->setTargets(bed.voice, {.gain = bed.gain});
    }

    const ClipCatalogue& catalogue;
    std::unique_ptr<Sound::Mixer> mixer;
    Sound::VoiceHandle car;

    eacp::Array<Ambience, 3> beds {Ambience {"rumble", 0.12f},
                                   Ambience {"rush", 0.06f},
                                   Ambience {"leaves", 0.05f, Bus::Dry}};
};
} // namespace

StereoRecording recordMixedScene(const ClipCatalogue& catalogue, int sampleRate)
{
    auto recording = StereoRecording {.sampleRate = sampleRate};
    recording.left.resize(sceneSeconds * sampleRate);
    recording.right.resize(sceneSeconds * sampleRate);

    auto left = eacp::Span<float> {recording.left.data(), recording.left.size()};
    auto right = eacp::Span<float> {recording.right.data(), recording.right.size()};

    auto scene = Scene {catalogue, sampleRate};

    for (auto tick = 0; tick < end; ++tick)
    {
        auto start = tick * sampleRate / ticksPerSecond;
        auto length = (tick + 1) * sampleRate / ticksPerSecond - start;

        scene.advanceTo(tick);
        scene.process(left.subspan(start, length), right.subspan(start, length));
    }

    return recording;
}
} // namespace blendiny::SoundOutput
