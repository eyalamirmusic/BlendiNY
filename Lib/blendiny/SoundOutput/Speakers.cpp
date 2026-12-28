#include "Speakers.h"

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <utility>

namespace blendiny::SoundOutput
{
namespace
{
using eacp::LOG;
using eacp::Time::Instant;
using eacp::Time::MS;

constexpr auto sampleRateWithoutDevice = 48000;
constexpr auto updateInterval = MS {100};
constexpr auto timeBetweenAttempts = MS {2000};
constexpr auto longestSilenceFromDevice = MS {3000};
constexpr auto unheardBlockSize = 512;

// After a longer pause of the main thread there is no use in catching up.
constexpr auto longestCatchUpSeconds = 1.0;

int chooseSampleRate(AudioStream& stream)
{
    auto preferred = stream.getPreferredSampleRate();
    return preferred > 0 ? preferred : sampleRateWithoutDevice;
}
} // namespace

Speakers::Speakers(eacp::OwningPointer<AudioStream> streamToUse)
    : stream(std::move(streamToUse))
    , sampleRate(chooseSampleRate(*stream))
    , mixer(sampleRate)
    , lastUpdate(Instant::now())
    , timer([this] { update(); }, updateInterval)
{
    unheardLeft.resize(unheardBlockSize);
    unheardRight.resize(unheardBlockSize);
    openStream(lastUpdate);

    if (!isOpen)
        LOG("No sound output: running silently");
}

Speakers::~Speakers()
{
    stream->close();
}

std::string Speakers::getDeviceName() const
{
    return isOpen ? stream->getDeviceName() : std::string {};
}

void Speakers::update(Instant now)
{
    auto elapsedSeconds = (now - lastUpdate).seconds();
    lastUpdate = now;

    if (isOpen && (!stream->keepRunning() || hasStalled(now)))
    {
        LOG("The sound output stopped");
        closeStream();
    }

    if (isOpen)
        return;

    renderNothingHeard(elapsedSeconds);

    if (now >= nextAttempt)
        openStream(now);
}

void Speakers::openStream(Instant now)
{
    nextAttempt = now + timeBetweenAttempts;
    lastProgress = now;

    isOpen =
        stream->open(sampleRate,
                     [this](eacp::Span<float> left, eacp::Span<float> right)
                     {
                         mixer.process(left, right);
                         numBlocksPlayed.fetch_add(1, std::memory_order_relaxed);
                     });

    if (isOpen)
        LOG("Playing through ", stream->getDeviceName(), " at ", sampleRate, " Hz");
}

void Speakers::closeStream()
{
    stream->close();
    isOpen = false;
}

bool Speakers::hasStalled(Instant now)
{
    auto numBlocks = numBlocksPlayed.load(std::memory_order_relaxed);

    if (numBlocks != std::exchange(lastNumBlocksPlayed, numBlocks))
        lastProgress = now;

    return now >= lastProgress + longestSilenceFromDevice;
}

void Speakers::renderNothingHeard(double seconds)
{
    auto samplesLeft =
        (int) (std::clamp(seconds, 0.0, longestCatchUpSeconds) * sampleRate);

    while (samplesLeft > 0)
    {
        auto numSamples = std::min(samplesLeft, unheardBlockSize);
        mixer.process({unheardLeft.data(), numSamples},
                      {unheardRight.data(), numSamples});
        samplesLeft -= numSamples;
    }
}
} // namespace blendiny::SoundOutput
