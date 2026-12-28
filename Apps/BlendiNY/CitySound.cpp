#include "CitySound.h"

#include <eacp/Core/Utils/Logging.h>

#include <random>
#include <utility>

using namespace blendiny;

namespace
{
constexpr auto secondsBetweenMixes = 0.044f;
constexpr auto longestStepMetres = 13.f;

std::uint32_t differentEachRun()
{
    return (std::uint32_t) std::random_device {}();
}
} // namespace

CitySound::Scene::Scene(Sound::Mixer& mixer,
                        std::shared_ptr<const LoadedCity> cityToUse,
                        const std::shared_ptr<const Sound::CityClips>& clips)
    : city(std::move(cityToUse))
    , ambience(mixer, clips, differentEachRun())
    , events(clips, differentEachRun())
    , steps(clips, differentEachRun())
{
}

CitySound::CitySound(eacp::OwningPointer<SoundOutput::AudioStream> stream)
    : speakers(std::move(stream))
{
}

void CitySound::start(std::shared_ptr<const LoadedCity> city,
                      std::shared_ptr<const Sound::CityClips> clips)
{
    scene.emplace(speakers.getMixer(), std::move(city), clips);
}

void CitySound::update(const CitySoundFrame& frame)
{
    clock += frame.seconds;

    if (frame.togglesMute)
    {
        muted = !muted;
        eacp::LOG(muted ? "Sound off" : "Sound on");
    }

    silenceOrResume();

    if (!scene || silent)
        return;

    addFootsteps(frame);
    secondsSinceMix += frame.seconds;

    if (secondsSinceMix >= secondsBetweenMixes)
        hearFrom(frame, std::exchange(secondsSinceMix, 0.f));
}

void CitySound::setFocused(bool hasFocus)
{
    focused = hasFocus;
    silenceOrResume();
}

void CitySound::silenceOrResume()
{
    auto shouldBeSilent = muted || !focused;

    if (shouldBeSilent == silent || !speakers.getMixer().setMuted(shouldBeSilent))
        return;

    silent = shouldBeSilent;

    if (silent || !scene)
        return;

    scene->events.restart();
    scene->steps.restart();
}

void CitySound::addFootsteps(const CitySoundFrame& frame)
{
    auto walk = std::optional<Sound::Walk> {};

    if (auto* walker = frame.walker)
        walk = {.metresWalked = walker->getDistanceWalked(),
                .isAirborne = walker->isAirborne(),
                .underfoot = scene->city->getSurroundings().underfootAt(
                    walker->getPosition().rounded())};

    if (auto step = scene->steps.advance(frame.seconds, walk))
        speakers.getMixer().start(step->clip, step->settings, step->bus);
}

void CitySound::hearFrom(const CitySoundFrame& frame, float seconds)
{
    auto& mixer = speakers.getMixer();
    auto last = std::exchange(lastCamera, frame.camera);

    if (last && eacp::Maths::distance(frame.camera, *last) > longestStepMetres)
        mixer.stopCityOneShots();

    listener.update({.body = frame.camera,
                     .camera = frame.camera,
                     .yaw = frame.yaw,
                     .velocity = std::nullopt,
                     .seconds = seconds});

    auto inputs = Sound::SoundInputs {};
    inputs.seconds = clock;
    inputs.yaw = frame.yaw;
    inputs.flyingHeight = frame.flyingHeight;

    scene->city->getSurroundings().describe(
        inputs, listener, {frame.camera.x, frame.camera.z});
    scene->ambience.update(inputs);

    for (auto& shot:
         scene->events.advance(seconds, Sound::CityEventConditions::from(inputs)))
        mixer.start(shot.clip, shot.settings, shot.bus);
}
