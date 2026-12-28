#include "Common.h"

#include <CitySound.h>

#include <blendiny/World/Terrain.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <concepts>
#include <memory>
#include <utility>

using namespace nano;

namespace CitySoundTests
{
using namespace blendiny;
using World::PointXZ;

constexpr auto sampleRate = 48000;
constexpr auto samplesPerFrame = 800;
constexpr auto framesPerSecond = sampleRate / samplesPerFrame;
constexpr auto secondsPerFrame = 1.f / framesPerSecond;

constexpr auto eyeHeight = 1.7f;
constexpr auto sheepMeadow = PointXZ {-1180.f, -5700.f};
constexpr auto madisonAvenueInMidtown = PointXZ {-237.f, -3870.f};
constexpr auto greeneStreetInSoho = PointXZ {-0.15f, -73.2f};

// Hands what the mixer renders to the test, at the test's pace.
class RecordingStream final : public SoundOutput::AudioStream
{
public:
    explicit RecordingStream(SoundOutput::RenderStereo& rendererToFill)
        : renderer(rendererToFill)
    {
    }

    int getPreferredSampleRate() override { return sampleRate; }

    bool open(int, SoundOutput::RenderStereo render) override
    {
        renderer = std::move(render);
        return true;
    }

    void close() override { renderer = {}; }
    bool keepRunning() override { return true; }
    std::string getDeviceName() const override { return "Recording"; }

private:
    SoundOutput::RenderStereo& renderer;
};

class MissingDevice final : public SoundOutput::AudioStream
{
public:
    int getPreferredSampleRate() override { return 0; }
    bool open(int, SoundOutput::RenderStereo) override { return false; }
    void close() override {}
    bool keepRunning() override { return false; }
    std::string getDeviceName() const override { return {}; }
};

// Mean squares, so they add up over time.
struct Loudness
{
    float total() const { return low + high; }

    float low = 0.f;
    float high = 0.f;
};

const std::shared_ptr<const Sound::CityClips>& cityClips()
{
    static const auto shared =
        std::make_shared<const Sound::CityClips>(Sound::makeCityClips());
    return shared;
}

CitySoundFrame onFootAt(PointXZ point)
{
    auto ground = city()->getWorld().getTerrain().heightAt(point);
    return {.camera = {point.x, ground + eyeHeight, point.z},
            .seconds = secondsPerFrame};
}

CitySoundFrame flyingAt(PointXZ point, float height)
{
    auto frame = onFootAt(point);
    frame.camera.y += height - eyeHeight;
    frame.flyingHeight = height;
    return frame;
}

struct Recorder
{
    Recorder() { sound.start(city(), cityClips()); }

    void play(const CitySoundFrame& frame)
    {
        sound.update(frame);
        renderer({left.data(), left.size()}, {right.data(), right.size()});
    }

    void play(const CitySoundFrame& frame, int seconds)
    {
        for (auto i = 0; i < seconds * framesPerSecond; ++i)
            play(frame);
    }

    // Splits the sound near 1500 Hz.
    Loudness listen(const CitySoundFrame& frame, int seconds)
    {
        return listen([&] { return frame; }, seconds);
    }

    template <typename NextFrame>
        requires std::invocable<NextFrame>
    Loudness listen(NextFrame&& nextFrame, int seconds)
    {
        constexpr auto smoothing = 0.18f;

        auto heard = Loudness {};
        auto bass = 0.f;
        auto numFrames = seconds * framesPerSecond;
        auto numSamples = (float) (numFrames * samplesPerFrame);

        for (auto i = 0; i < numFrames; ++i)
        {
            play(nextFrame());

            for (auto sample = 0; sample < samplesPerFrame; ++sample)
            {
                auto middle = left[sample] + right[sample];
                bass += smoothing * (middle - bass);
                auto treble = middle - bass;
                heard.low += bass * bass / numSamples;
                heard.high += treble * treble / numSamples;
            }
        }

        return heard;
    }

    void toggleMute(CitySoundFrame frame)
    {
        frame.togglesMute = true;
        play(frame);
    }

    SoundOutput::RenderStereo renderer;
    CitySound sound {EA::makeOwned<RecordingStream>(renderer)};
    eacp::Vector<float> left = eacp::Vector<float>(samplesPerFrame);
    eacp::Vector<float> right = eacp::Vector<float>(samplesPerFrame);
};

auto tCitySoundPlaces = test("CitySound/theStreetTakesOverFromTheLeaves") = []
{
    constexpr auto settlingSeconds = 2;
    constexpr auto walkingSeconds = 30;
    constexpr auto listeningSeconds = 8;

    auto recorder = Recorder {};
    recorder.play(onFootAt(sheepMeadow), settlingSeconds);
    auto park = recorder.listen(onFootAt(sheepMeadow), listeningSeconds);

    constexpr auto numFrames = walkingSeconds * framesPerSecond;

    for (auto i = 0; i < numFrames; ++i)
    {
        auto progress = (float) i / numFrames;
        recorder.play(onFootAt(
            {std::lerp(sheepMeadow.x, madisonAvenueInMidtown.x, progress),
             std::lerp(sheepMeadow.z, madisonAvenueInMidtown.z, progress)}));
    }

    recorder.play(onFootAt(madisonAvenueInMidtown), settlingSeconds);
    auto avenue =
        recorder.listen(onFootAt(madisonAvenueInMidtown), listeningSeconds);

    check(park.low > 0.f);
    check(avenue.low > 1.3f * park.low);
    check(avenue.high < 0.6f * park.high);
};

auto tCitySoundHeight = test("CitySound/theCityFadesWithHeight") = []
{
    constexpr auto settlingSeconds = 2;
    constexpr auto listeningSeconds = 8;
    constexpr auto high = 250.f;

    auto recorder = Recorder {};
    auto street = onFootAt(madisonAvenueInMidtown);
    recorder.play(street, settlingSeconds);
    auto below = recorder.listen(street, listeningSeconds);

    auto sky = flyingAt(madisonAvenueInMidtown, high);
    recorder.play(sky, settlingSeconds);
    auto above = recorder.listen(sky, listeningSeconds);

    check(above.high < 0.6f * below.high);
    check(above.low > 0.f);
};

auto tCitySoundMute = test("CitySound/muteSilencesItUntilTheNextPress") = []
{
    auto frame = onFootAt(sheepMeadow);
    auto recorder = Recorder {};
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() > 0.f);

    recorder.toggleMute(frame);
    check(recorder.sound.isMuted());
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() < 1.e-9f);

    recorder.toggleMute(frame);
    check(!recorder.sound.isMuted());
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() > 1.e-6f);
};

auto tCitySoundFocus = test("CitySound/losingFocusSilencesItUntilFocusReturns") = []
{
    auto frame = onFootAt(sheepMeadow);
    auto recorder = Recorder {};
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() > 0.f);

    recorder.sound.setFocused(false);
    check(!recorder.sound.isMuted());
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() < 1.e-9f);

    recorder.sound.setFocused(true);
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() > 1.e-6f);
};

auto tCitySoundFocusAndMute = test("CitySound/focusDoesNotUndoAMute") = []
{
    auto frame = onFootAt(sheepMeadow);
    auto recorder = Recorder {};
    recorder.play(frame, 1);
    recorder.toggleMute(frame);

    recorder.sound.setFocused(false);
    recorder.sound.setFocused(true);
    check(recorder.sound.isMuted());
    recorder.play(frame, 1);
    check(recorder.listen(frame, 1).total() < 1.e-9f);
};

auto tCitySoundLoading = test("CitySound/isSilentUntilItIsLoadedAndFocused") = []
{
    auto renderer = SoundOutput::RenderStereo {};
    auto sound = CitySound {EA::makeOwned<RecordingStream>(renderer)};
    auto left = eacp::Vector<float>(samplesPerFrame);
    auto right = eacp::Vector<float>(samplesPerFrame);
    auto frame = onFootAt(sheepMeadow);

    auto loudestInOneSecond = [&]
    {
        auto loudest = 0.f;

        for (auto i = 0; i < framesPerSecond; ++i)
        {
            sound.update(frame);
            renderer({left.data(), left.size()}, {right.data(), right.size()});

            for (auto sample: left)
                loudest = std::max(loudest, std::abs(sample));
        }

        return loudest;
    };

    check(loudestInOneSecond() == 0.f);
    sound.setFocused(false);
    sound.start(city(), cityClips());
    check(loudestInOneSecond() == 0.f);
    sound.setFocused(true);
    check(loudestInOneSecond() > 0.f);
};

auto tCitySoundSteps = test("CitySound/aRunnerIsHeardRunning") = []
{
    constexpr auto listeningSeconds = 5;

    auto& world = city()->getWorld();
    auto walker =
        Movement::Walker {world, {greeneStreetInSoho.x, greeneStreetInSoho.z}};

    auto nextFrame = [&](double forward)
    {
        walker.update(world, {.forward = forward, .run = 1.0}, secondsPerFrame);
        auto frame = onFootAt(walker.getPosition().rounded());
        frame.walker = &walker;
        return frame;
    };

    auto recorder = Recorder {};
    recorder.play(nextFrame(0.0), 2);

    auto standing =
        recorder.listen([&] { return nextFrame(0.0); }, listeningSeconds);
    auto running = recorder.listen([&] { return nextFrame(1.0); }, listeningSeconds);

    check(walker.getDistanceWalked() > 10.0);
    check(running.high > 1.5f * standing.high);
};

auto tCitySoundDriving =
    test("CitySound/noStepsAreHeardWhileDrivingOrOnGettingOut") = []
{
    constexpr auto listeningSeconds = 5;

    auto& world = city()->getWorld();
    auto walker =
        Movement::Walker {world, {greeneStreetInSoho.x, greeneStreetInSoho.z}};

    auto runningFrame = [&]
    {
        walker.update(world, {.forward = 1.0, .run = 1.0}, secondsPerFrame);
        auto frame = onFootAt(walker.getPosition().rounded());
        frame.walker = &walker;
        return frame;
    };

    auto drivingFrame = [&]
    {
        auto frame = runningFrame();
        frame.walker = nullptr;
        return frame;
    };

    auto standingFrame = [&]
    {
        auto frame = onFootAt(walker.getPosition().rounded());
        frame.walker = &walker;
        return frame;
    };

    auto recorder = Recorder {};
    recorder.play(standingFrame(), 2);

    auto running = recorder.listen(runningFrame, listeningSeconds);
    recorder.play(drivingFrame(), 1);
    auto driving = recorder.listen(drivingFrame, listeningSeconds);
    auto gotOut = recorder.listen(standingFrame, listeningSeconds);

    check(running.high > 1.5f * driving.high);
    check(running.high > 1.5f * gotOut.high);
};

auto tLoadedCityGround = test("LoadedCity/sohoHasCobblesRoadsAndPavements") = []
{
    using Sound::Footsteps;

    auto soho = World::Soho::embedded();
    auto& surroundings = city()->getSurroundings();
    auto& cobbled = soho.northSouthStreets[1];
    auto& crossing = soho.eastWestStreets[1];
    auto betweenX = (cobbled.centre + soho.northSouthStreets[2].centre) * 0.5f;
    auto betweenZ = (soho.eastWestStreets[0].centre + crossing.centre) * 0.5f;
    auto pavement = cobbled.centre + cobbled.halfWidth - 1.f;

    check(surroundings.underfootAt({cobbled.centre, betweenZ}) == &Footsteps::stone);
    check(surroundings.underfootAt({cobbled.centre, crossing.centre})
          == &Footsteps::stone);
    check(surroundings.underfootAt({betweenX, crossing.centre}) == &Footsteps::road);
    check(surroundings.underfootAt({pavement, betweenZ}) == &Footsteps::concrete);
    check(surroundings.underfootAt(sheepMeadow) == &Footsteps::grass);
};

auto tCitySoundNoDevice = test("CitySound/runsWithoutADevice") = []
{
    auto sound = CitySound {EA::makeOwned<MissingDevice>()};
    sound.start(city(), cityClips());
    auto frame = onFootAt(sheepMeadow);

    for (auto i = 0; i < framesPerSecond; ++i)
        sound.update(frame);

    frame.togglesMute = true;
    sound.update(frame);
    check(sound.isMuted());
};
} // namespace CitySoundTests
