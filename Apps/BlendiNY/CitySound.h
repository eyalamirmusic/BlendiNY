#pragma once

#include "LoadedCity.h"

#include <blendiny/Movement/Walker.h>
#include <blendiny/Sound/CityEvents.h>
#include <blendiny/Sound/WalkingSteps.h>
#include <blendiny/SoundOutput/Speakers.h>

#include <memory>
#include <optional>

struct CitySoundFrame
{
    // World metres.
    eacp::Maths::Vec3 camera;

    // Metres above the ground. Empty unless flying.
    std::optional<float> flyingHeight;

    // Null unless on foot.
    const blendiny::Movement::Walker* walker = nullptr;

    // Radians: 0 looks uptown (-z) and grows clockwise seen from above.
    float yaw = 0.f;

    // Since the last frame.
    float seconds = 0.f;

    // Turns the sound off, or on again.
    bool togglesMute = false;
};

// Plays the city as heard from the camera, and the player's footsteps. Main thread
// only.
class CitySound
{
public:
    explicit CitySound(eacp::OwningPointer<blendiny::SoundOutput::AudioStream>
                           stream = blendiny::SoundOutput::makeDeviceStream());

    // Nothing is heard until this is called.
    void start(std::shared_ptr<const LoadedCity> city,
               std::shared_ptr<const blendiny::Sound::CityClips> clips);

    // Call once a frame.
    void update(const CitySoundFrame& frame);

    // Without focus nothing is heard. Takes effect even if no update() follows.
    void setFocused(bool hasFocus);

    // Whether the player turned the sound off.
    bool isMuted() const { return muted; }

private:
    struct Scene
    {
        Scene(blendiny::Sound::Mixer& mixer,
              std::shared_ptr<const LoadedCity> cityToUse,
              const std::shared_ptr<const blendiny::Sound::CityClips>& clips);

        std::shared_ptr<const LoadedCity> city;
        blendiny::Sound::Ambience ambience;
        blendiny::Sound::CityEvents events;
        blendiny::Sound::WalkingSteps steps;
    };

    void silenceOrResume();
    void addFootsteps(const CitySoundFrame& frame);
    void hearFrom(const CitySoundFrame& frame, float seconds);

    blendiny::SoundOutput::Speakers speakers;
    std::optional<Scene> scene;
    blendiny::Sound::Listener listener;

    std::optional<eacp::Maths::Vec3> lastCamera;
    double clock = 0.0;
    float secondsSinceMix = 0.f;

    bool muted = false;
    bool focused = true;

    // What the mixer was last told.
    bool silent = false;
};
