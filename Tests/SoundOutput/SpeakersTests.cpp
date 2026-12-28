#include <blendiny/SoundOutput/Speakers.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <utility>

using namespace nano;

namespace SpeakersTests
{
using namespace blendiny;
using eacp::Time::Instant;
using eacp::Time::MS;
using SoundOutput::Speakers;

// What a test does to the device, and what it sees of the stream.
struct FakeDevice
{
    void render()
    {
        left.resize(480);
        right.resize(480);
        renderer({left.data(), left.size()}, {right.data(), right.size()});
    }

    bool isHeard() const
    {
        return std::any_of(
            left.begin(), left.end(), [](float sample) { return sample != 0.f; });
    }

    bool isPresent = true;
    int preferredRate = 44100;

    bool isRunning = false;
    int openedRate = 0;
    int numOpens = 0;
    int numCloses = 0;
    SoundOutput::RenderStereo renderer;
    eacp::Vector<float> left;
    eacp::Vector<float> right;
};

class FakeStream final : public SoundOutput::AudioStream
{
public:
    explicit FakeStream(FakeDevice& deviceToUse)
        : device(deviceToUse)
    {
    }

    int getPreferredSampleRate() override
    {
        return device.isPresent ? device.preferredRate : 0;
    }

    bool open(int sampleRate, SoundOutput::RenderStereo render) override
    {
        ++device.numOpens;
        device.openedRate = sampleRate;
        device.renderer = std::move(render);
        device.isRunning = device.isPresent;
        return device.isRunning;
    }

    void close() override
    {
        ++device.numCloses;
        device.isRunning = false;
        device.renderer = {};
    }

    bool keepRunning() override { return device.isRunning; }
    std::string getDeviceName() const override { return "Fake"; }

private:
    FakeDevice& device;
};

eacp::OwningPointer<SoundOutput::AudioStream> streamTo(FakeDevice& device)
{
    return EA::makeOwned<FakeStream>(device);
}

Sound::ClipPtr makeTone(double seconds)
{
    auto clip = Sound::Clip {};
    clip.samples.resize((int) (seconds * clip.sampleRate), 0.5f);
    return std::make_shared<const Sound::Clip>(std::move(clip));
}

auto tSpeakersRate = test("Speakers/takesItsRateFromTheDevice") = []
{
    auto device = FakeDevice {};
    auto speakers = Speakers {streamTo(device)};

    check(speakers.hasDevice());
    check(speakers.getSampleRate() == 44100);
    check(device.openedRate == 44100);
    check(speakers.getDeviceName() == "Fake");
};

auto tSpeakersPlay = test("Speakers/playTheMixer") = []
{
    auto device = FakeDevice {};
    auto speakers = Speakers {streamTo(device)};

    speakers.getMixer().start(makeTone(1.0));
    device.render();

    check(device.isHeard());
};

auto tSpeakersSilentTime = test("Speakers/soundsEndWithoutADevice") = []
{
    auto device = FakeDevice {.isPresent = false};
    auto speakers = Speakers {streamTo(device)};
    auto start = Instant::now();
    auto sound = speakers.getMixer().start(makeTone(0.5));

    check(sound.isValid());
    check(!speakers.hasDevice());
    check(speakers.getDeviceName().empty());

    speakers.update(start + MS {300});
    check(speakers.getMixer().isPlaying(sound));

    speakers.update(start + MS {700});
    check(!speakers.getMixer().isPlaying(sound));
};

auto tSpeakersDeviceAppears = test("Speakers/findADeviceThatAppearsLater") = []
{
    auto device = FakeDevice {.isPresent = false};
    auto speakers = Speakers {streamTo(device)};
    auto start = Instant::now();
    auto rate = speakers.getSampleRate();

    device.isPresent = true;
    speakers.update(start + MS {1000});
    check(!speakers.hasDevice());

    speakers.update(start + MS {2100});
    check(speakers.hasDevice());
    check(device.openedRate == rate);
};

auto tSpeakersDeviceChanges = test("Speakers/keepSoundsWhenTheDeviceChanges") = []
{
    auto device = FakeDevice {};
    auto speakers = Speakers {streamTo(device)};
    auto start = Instant::now();
    auto loop = speakers.getMixer().start(makeTone(1.0), {.looping = true});
    device.render();

    device.isRunning = false;
    device.preferredRate = 96000;
    speakers.update(start + MS {2100});

    check(speakers.hasDevice());
    check(device.numOpens == 2);
    check(device.numCloses == 1);
    check(device.openedRate == 44100);
    check(speakers.getMixer().isPlaying(loop));

    device.render();
    check(device.isHeard());
};

auto tSpeakersNoHurry = test("Speakers/doNotReopenABrokenDeviceAllTheTime") = []
{
    auto device = FakeDevice {};
    auto speakers = Speakers {streamTo(device)};
    auto start = Instant::now();

    device.isPresent = false;
    device.isRunning = false;

    for (auto tick = 1; tick <= 100; ++tick)
        speakers.update(start + MS {100 * tick});

    check(!speakers.hasDevice());
    check(device.numOpens <= 6);
};

auto tSpeakersStall = test("Speakers/reopenADeviceThatStoppedAsking") = []
{
    auto device = FakeDevice {};
    auto speakers = Speakers {streamTo(device)};
    auto start = Instant::now();

    for (auto tick = 1; tick <= 50; ++tick)
    {
        device.render();
        speakers.update(start + MS {100 * tick});
    }

    check(device.numOpens == 1);

    for (auto tick = 51; tick <= 85; ++tick)
        speakers.update(start + MS {100 * tick});

    check(device.numOpens == 2);
};

auto tSpeakersAudioThread = test("Speakers/playOnARealAudioThread") = []
{
    auto speakers = Speakers {SoundOutput::makeSimulatedStream()};
    auto& mixer = speakers.getMixer();
    auto sound = mixer.start(makeTone(0.05));

    check(speakers.hasDevice());
    check(eacp::Time::waitUntil([&] { return !mixer.isPlaying(sound); }, MS {5000}));
};

auto tSpeakersDestruction = test("Speakers/canGoAwayWhilePlaying") = []
{
    for (auto round = 0; round < 10; ++round)
    {
        auto speakers = Speakers {SoundOutput::makeSimulatedStream()};
        speakers.getMixer().start(makeTone(0.5), {.looping = true});
        eacp::Time::sleep(MS {5});
        check(speakers.hasDevice());
    }
};
} // namespace SpeakersTests
