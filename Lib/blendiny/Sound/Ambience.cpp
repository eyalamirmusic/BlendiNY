#include "Ambience.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace blendiny::Sound
{
namespace
{
struct AmbientLoop
{
    Clip CityClips::* clip;
    VoiceTargets AmbientMix::* targets;
    Bus bus = Bus::Dry;
    float speed = 1.f;
    float pan = 0.f;
};

constexpr AmbientLoop ambientLoops[] = {
    {&CityClips::rush, &AmbientMix::leftAir, Bus::Street, 0.739f, -0.58f},
    {&CityClips::rush, &AmbientMix::rightAir, Bus::Street, 1.061f, 0.635f},
    {&CityClips::rumble, &AmbientMix::distantCity, Bus::Street, 0.67f},
    {&CityClips::leaves, &AmbientMix::leaves, Bus::Dry, 0.83f},
    {&CityClips::rush, &AmbientMix::waves, Bus::Dry, 0.816f},
    {&CityClips::rumble, &AmbientMix::flyingWind, Bus::Dry, 0.544f},
    {&CityClips::rush, &AmbientMix::ventilation, Bus::Room, 0.613f},
    {&CityClips::hum, &AmbientMix::hum, Bus::Room}};

float closeness(float metres, float reach)
{
    return std::clamp(1.f - metres / reach, 0.f, 1.f);
}

float sineAt(double seconds, double radiansPerSecond)
{
    return (float) std::sin(radiansPerSecond * seconds);
}

float cosineAt(double seconds, double radiansPerSecond)
{
    return (float) std::cos(radiansPerSecond * seconds);
}

float breezeAt(double seconds)
{
    return 1.f + 0.13f * sineAt(seconds, 0.63) + 0.099f * cosineAt(seconds, 1.33);
}

// How much of the outdoors reaches the ears.
struct Audibility
{
    explicit Audibility(const SoundInputs& inputs)
    {
        constexpr auto metresBeforeFading = 2.f;

        if (inputs.flyingHeight)
        {
            flight = std::max(0.f, *inputs.flyingHeight - metresBeforeFading);
        }
        else
        {
            hall = inputs.hall;
            quiet = inputs.quiet;
        }

        outside = closeness(flight, 94.f) * (1.f - inputs.underground)
                  * (1.f - 0.77f * inputs.enclosure)
                  * (1.f - 0.94f * inputs.roadTunnel);

        open = outside * (1.f - quiet);

        city = (1.f - 0.763f * inputs.park) * (1.f - 0.46f * inputs.water)
               * (1.f - 0.96f * inputs.underground) * (1.f - quiet)
               * (1.f - 0.653f * inputs.enclosure)
               * (1.f - 0.73f * inputs.roadTunnel)
               * (0.127f + 0.873f * closeness(flight, 145.f));
    }

    float flight = 0.f;
    float hall = 0.f;
    float quiet = 0.f;

    float outside = 0.f;
    float open = 0.f;
    float city = 0.f;
};

void mixStreet(AmbientMix& mix, const SoundInputs& inputs, const Audibility& heard)
{
    auto seconds = inputs.seconds;
    auto traffic = inputs.trafficDensity;

    mix.leftAir.gain =
        (0.046f + 0.053f * traffic) * (1.f + 0.145f * sineAt(seconds, 0.432));
    mix.rightAir.gain =
        (0.038f + 0.056f * traffic) * (1.f + 0.144f * cosineAt(seconds, 0.274));
    mix.distantCity.gain = (0.104f + 0.052f * traffic) * breezeAt(seconds);

    mix.streetGain = heard.city * (1.f + 0.123f * inputs.window);
    mix.streetCutoffHz =
        376.f
        + 7830.f * (1.f - inputs.underground) * (1.f - heard.quiet)
              * closeness(heard.flight, 129.f)
              * (1.f - 0.828f * inputs.enclosure + 0.043f * inputs.window)
              * (1.f - 0.72f * inputs.roadTunnel);
}

void mixNature(AmbientMix& mix, const SoundInputs& inputs, const Audibility& heard)
{
    auto seconds = inputs.seconds;

    mix.leaves.gain =
        heard.open * (0.016f + 0.203f * inputs.park) * breezeAt(seconds);
    mix.leaves.pan = 0.39f * inputs.treePan;

    mix.waves.gain =
        inputs.water * heard.outside * (1.f - 0.773f * heard.quiet)
        * (0.19f + 0.041f * sineAt(seconds, 0.81) + 0.031f * sineAt(seconds, 1.69));
    mix.waves.pan = panOfWater(inputs);
    mix.waves.speed = 0.856f + 0.1f * sineAt(seconds, 0.31);

    if (inputs.flyingHeight)
        mix.flyingWind.gain = (0.018f + 0.088f * std::min(1.f, heard.flight / 95.f))
                              * breezeAt(seconds);

    mix.flyingWind.speed = 0.443f + 0.35f * std::min(1.f, heard.flight / 143.f);
}

void mixInterior(AmbientMix& mix, const SoundInputs& inputs, const Audibility& heard)
{
    auto underground = inputs.underground;
    auto hall = heard.hall;

    mix.ventilation.gain = 0.076f * underground + 0.037f * hall;
    mix.hum.gain = 0.092f * underground + 0.044f * hall;

    auto tube = inputs.roadTunnel * (1.f - 0.36f * inputs.enclosure);
    auto walls = inputs.facades * heard.open * (1.f - hall);

    mix.earlyReflection = 0.022f + 0.31f * hall + 0.279f * underground
                          + 0.277f * tube + 0.139f * walls;
    mix.lateReflection = 0.014f + 0.277f * hall + 0.251f * underground
                         + 0.218f * tube + 0.076f * walls;
}
} // namespace

AmbientMix mixAmbience(const SoundInputs& inputs)
{
    auto heard = Audibility {inputs};
    auto mix = AmbientMix {};

    mixStreet(mix, inputs, heard);
    mixNature(mix, inputs, heard);
    mixInterior(mix, inputs, heard);

    return mix;
}

OutdoorClarity OutdoorClarity::of(const SoundInputs& inputs)
{
    auto heard = Audibility {inputs};
    return {heard.open, heard.city};
}

float panOfWater(const SoundInputs& inputs)
{
    return inputs.waterPan.value_or(0.31f * std::cos(inputs.yaw));
}

Ambience::Ambience(Mixer& mixerToUse,
                   std::shared_ptr<const CityClips> clipsToUse,
                   std::uint32_t seed)
    : mixer(mixerToUse)
    , clips(std::move(clipsToUse))
    , random(seed)
{
    static_assert(std::size(ambientLoops) == numLoops);
}

Ambience::~Ambience()
{
    constexpr auto fadeSeconds = 0.022f;

    for (auto voice: voices)
        mixer.stop(voice, fadeSeconds);
}

void Ambience::update(const SoundInputs& inputs)
{
    auto mix = mixAmbience(inputs);

    for (auto index = 0; index < numLoops; ++index)
    {
        auto& voice = voices[index];

        if (!mixer.isPlaying(voice))
            voice = startLoop(index);

        mixer.setTargets(voice, mix.*ambientLoops[index].targets);
    }

    mixer.glideBus(BusControl::StreetGain, mix.streetGain);
    mixer.glideBus(BusControl::StreetCutoff, mix.streetCutoffHz);
    mixer.glideBus(BusControl::EarlyReflection, mix.earlyReflection);
    mixer.glideBus(BusControl::LateReflection, mix.lateReflection);
}

VoiceHandle Ambience::startLoop(int index)
{
    const auto& loop = ambientLoops[index];
    const auto& clip = (*clips).*loop.clip;
    auto clipSeconds = (double) clip.samples.size() / clip.sampleRate;

    return mixer.start({clips, &clip},
                       {.gain = 0.f,
                        .pan = loop.pan,
                        .speed = loop.speed,
                        .looping = true,
                        .offsetSeconds = (float) (random.unit() * clipSeconds),
                        .durationSeconds = std::nullopt},
                       loop.bus);
}
} // namespace blendiny::Sound
