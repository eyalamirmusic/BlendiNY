#include "WavFiles.h"

#include <MakeASound/Files/FileStreams.h>
#include <MakeASound/Files/WavWriter.h>

#include <eacp/Core/Utils/Files.h>

#include <stdexcept>

namespace blendiny::SoundOutput
{
namespace
{
constexpr auto sceneSampleRate = 48000;

template <int numChannels>
void writeChannels(const eacp::FilePath& path,
                   int sampleRate,
                   const eacp::Array<const float*, numChannels>& channels,
                   int numSamples)
{
    auto sink = MakeASound::Files::FileSink {path};
    auto writer = MakeASound::Files::WavWriter {};

    auto options = MakeASound::Files::WavWriterOptions {};
    options.sampleRate = sampleRate;
    options.numChannels = numChannels;
    options.bitDepth = MakeASound::Files::BitDepth::float32;

    auto isWritten = sink.isOpen() && writer.open(sink, options)
                     && writer.write(channels.data(), numSamples) && writer.finish()
                     && sink.close();

    if (!isWritten)
        throw std::runtime_error("Cannot write " + path.str());
}
} // namespace

void writeWav(const eacp::FilePath& path, const Sound::Clip& clip)
{
    writeChannels<1>(
        path, clip.sampleRate, {clip.samples.data()}, clip.samples.size());
}

void writeWav(const eacp::FilePath& path, const StereoRecording& recording)
{
    writeChannels<2>(path,
                     recording.sampleRate,
                     {recording.left.data(), recording.right.data()},
                     recording.left.size());
}

int writeAllSounds(const eacp::FilePath& folder, const ClipCatalogue& catalogue)
{
    if (!eacp::Files::createDirectories(folder))
        throw std::runtime_error("Cannot create " + folder.str());

    for (const auto& entry: catalogue)
        writeWav(folder / (entry.name + ".wav"), *entry.clip);

    writeWav(folder / "mixed-scene.wav",
             recordMixedScene(catalogue, sceneSampleRate));

    return catalogue.size() + 1;
}
} // namespace blendiny::SoundOutput
