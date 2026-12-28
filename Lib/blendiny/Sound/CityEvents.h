#pragma once

#include "ClipBank.h"
#include "Mixer.h"

namespace blendiny::Sound
{
struct SoundInputs;

// Everything but the pan is 0 to 1.
struct CityEventConditions
{
    static CityEventConditions from(const SoundInputs& inputs);

    // How much of the surroundings is park, and how much is water.
    float park = 0.f;
    float water = 0.f;

    // How clearly the open air is heard: 0 underground, indoors or high up.
    float openAir = 0.f;

    // How clearly the streets are heard.
    float city = 0.f;

    float trafficDensity = 0.f;

    // Gulls live by the river, not by a pond.
    bool nearRiver = false;

    // Where the water lies, -1 to 1.
    float waterPan = 0.f;
};

struct OneShot
{
    ClipPtr clip;
    VoiceSettings settings;
    Bus bus = Bus::Dry;
};

using OneShots = eacp::Vector<OneShot>;

// Birds, gulls and a distant car horn, each at random intervals. Whether one is
// heard is decided when its time comes. Main thread only.
class CityEvents
{
public:
    CityEvents(std::shared_ptr<const CityClips> clipsToUse, std::uint32_t seed);

    // The sounds to start now. However long the step, each kind comes at most once.
    // Do not call while the city is held or muted.
    OneShots advance(float seconds, const CityEventConditions& conditions);

    // Call when the mixer's hold ends, so that nothing sounds at once.
    void resumeAfterHold();

    // Call when the city is unmuted. Starts all waits again.
    void restart();

private:
    class Countdown
    {
    public:
        void start(double seconds) { secondsLeft = seconds; }
        void waitAtLeast(double seconds);
        void advance(double seconds) { secondsLeft -= seconds; }
        bool isOver() const { return secondsLeft < 0.0; }

    private:
        double secondsLeft = 0.0;
    };

    double randomBetween(double low, double high);

    void addBirds(OneShots& shots, const CityEventConditions& conditions);
    void addGull(OneShots& shots, const CityEventConditions& conditions);
    void addHorn(OneShots& shots, const CityEventConditions& conditions);

    std::shared_ptr<const CityClips> clips;
    RandomStream random;

    Countdown birds;
    Countdown gull;
    Countdown horn;
};
} // namespace blendiny::Sound
