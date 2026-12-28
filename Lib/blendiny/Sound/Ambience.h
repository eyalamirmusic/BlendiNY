#pragma once

#include "ClipBank.h"
#include "Mixer.h"

namespace blendiny::Sound
{
// What the ambience hears of the game. Amounts are 0 to 1, and the defaults are
// an empty street far from parks and water.
struct SoundInputs
{
    // The audio clock. Moves the breeze and the waves.
    double seconds = 0.0;

    // The camera's, in radians, as in ListenerInput.
    float yaw = 0.f;

    // Metres from the ground to the ears. Empty unless flying.
    std::optional<float> flyingHeight;

    float park = 0.f;
    float water = 0.f;

    // Towards the nearest water, -1 to 1. Empty if the player is over it.
    std::optional<float> waterPan;

    // The water is a river, not a pond.
    bool nearRiver = false;

    // Towards the trees nearby, -1 to 1.
    float treePan = 0.f;

    // How much of a hall surrounds the player, and how far it shuts the street
    // out.
    float hall = 0.f;
    float quiet = 0.f;

    // 1 is a subway platform.
    float underground = 0.f;

    float roadTunnel = 0.f;

    // Inside a closed vehicle, and beside its window.
    float enclosure = 0.f;
    float window = 0.f;

    // Building walls close by.
    float facades = 0.f;

    float trafficDensity = 0.f;
};

struct AmbientMix
{
    VoiceTargets leftAir;
    VoiceTargets rightAir;
    VoiceTargets distantCity;
    VoiceTargets leaves;
    VoiceTargets waves;
    VoiceTargets flyingWind;
    VoiceTargets ventilation;
    VoiceTargets hum;

    float streetGain = 0.f;
    float streetCutoffHz = 0.f;
    float earlyReflection = 0.f;
    float lateReflection = 0.f;
};

AmbientMix mixAmbience(const SoundInputs& inputs);

// How clearly the player hears the open air and the streets, from 0 to 1.
struct OutdoorClarity
{
    static OutdoorClarity of(const SoundInputs& inputs);

    float openAir = 0.f;
    float city = 0.f;
};

// Where the waves are heard from, even right over the water.
float panOfWater(const SoundInputs& inputs);

// Keeps the city's endless loops running. Main thread only. The mixer must
// outlive it.
class Ambience
{
public:
    // The seed picks where in its clip each loop starts.
    Ambience(Mixer& mixerToUse,
             std::shared_ptr<const CityClips> clipsToUse,
             std::uint32_t seed);
    ~Ambience();

    Ambience(const Ambience&) = delete;
    Ambience& operator=(const Ambience&) = delete;

    // Call every 20 to 50 ms, but not while the mixer is held or muted: that would
    // turn the loops up again.
    void update(const SoundInputs& inputs);

private:
    static constexpr auto numLoops = 8;

    VoiceHandle startLoop(int index);

    Mixer& mixer;
    std::shared_ptr<const CityClips> clips;
    RandomStream random;
    eacp::Array<VoiceHandle, numLoops> voices;
};
} // namespace blendiny::Sound
