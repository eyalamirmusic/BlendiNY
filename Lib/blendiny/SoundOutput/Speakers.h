#pragma once

#include "DeviceStream.h"

#include <blendiny/Sound/Mixer.h>

#include <eacp/Core/Threads/Timer.h>
#include <eacp/Core/Utils/Time.h>

#include <atomic>

namespace blendiny::SoundOutput
{
// Owns a mixer and plays it. Without a device, time still passes for the mixer, so
// sounds end when they should, and the device is looked for again every few
// seconds. Main thread only.
class Speakers
{
public:
    explicit Speakers(
        eacp::OwningPointer<AudioStream> streamToUse = makeDeviceStream());
    ~Speakers();

    Speakers(const Speakers&) = delete;
    Speakers& operator=(const Speakers&) = delete;

    // The same mixer for as long as this lives: what plays goes on when the device
    // changes. Its process() must be left alone.
    Sound::Mixer& getMixer() noexcept { return mixer; }

    // Fixed by the first device, in Hz.
    int getSampleRate() const noexcept { return sampleRate; }

    // False while the game runs silently for lack of a device.
    bool hasDevice() const noexcept { return isOpen; }

    // Empty without a device.
    std::string getDeviceName() const;

    // Follows the device and the time. A timer calls this while an event loop
    // runs; without one, call it several times a second.
    void update(eacp::Time::Instant now = eacp::Time::Instant::now());

private:
    void openStream(eacp::Time::Instant now);
    void closeStream();
    bool hasStalled(eacp::Time::Instant now);
    void renderNothingHeard(double seconds);

    eacp::OwningPointer<AudioStream> stream;
    int sampleRate;
    Sound::Mixer mixer;
    bool isOpen = false;

    std::atomic<std::uint32_t> numBlocksPlayed {0};
    std::uint32_t lastNumBlocksPlayed = 0;
    eacp::Time::Instant lastProgress;

    eacp::Time::Instant lastUpdate;
    eacp::Time::Instant nextAttempt;

    eacp::Vector<float> unheardLeft;
    eacp::Vector<float> unheardRight;

    eacp::Threads::Timer timer;
};
} // namespace blendiny::SoundOutput
