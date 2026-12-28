#include <blendiny/SoundOutput/WavFiles.h>

#include <MakeASound/Files/AudioFileLoading.h>

#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/TemporaryFile.h>

#include <NanoTest/NanoTest.h>

#include <stdexcept>

using namespace nano;

namespace WavFilesTests
{
using namespace blendiny;

auto tWavMono = test("WavFiles/clipReadsBackAsWritten") = []
{
    auto file = eacp::TemporaryFile {".wav"};
    auto clip =
        Sound::Clip {.sampleRate = 24000, .samples = {0.f, 0.5f, -1.25f, 0.932f}};

    SoundOutput::writeWav(file.path(), clip);
    auto loaded = MakeASound::Files::loadAudioFile(file.path());

    check(loaded.has_value());
    check(loaded->sampleRate == 24000.0);
    check(loaded->audio.getNumChannels() == 1);
    check(loaded->audio.getNumSamples() == clip.samples.size());

    for (auto i = 0; i < clip.samples.size(); ++i)
        check(loaded->audio.getChannelPointer(0)[i] == clip.samples[i]);
};

auto tWavStereo = test("WavFiles/recordingKeepsItsSidesApart") = []
{
    auto file = eacp::TemporaryFile {".wav"};
    auto recording = SoundOutput::StereoRecording {
        .sampleRate = 44100, .left = {0.5f, 0.5f}, .right = {-0.5f, -0.5f}};

    SoundOutput::writeWav(file.path(), recording);
    auto loaded = MakeASound::Files::loadAudioFile(file.path());

    check(loaded.has_value());
    check(loaded->sampleRate == 44100.0);
    check(loaded->audio.getNumChannels() == 2);
    check(loaded->audio.getChannelPointer(0)[1] > 0.4f);
    check(loaded->audio.getChannelPointer(1)[1] < -0.4f);
};

auto tWavFailure = test("WavFiles/anUnwritableFolderIsReported") = []
{
    auto file = eacp::TemporaryFile {};
    eacp::Files::writeFile(file.path(), "not a folder");
    auto hasThrown = false;

    try
    {
        SoundOutput::writeAllSounds(file.path(), {});
    }
    catch (const std::runtime_error&)
    {
        hasThrown = true;
    }

    check(hasThrown);
};
} // namespace WavFilesTests
