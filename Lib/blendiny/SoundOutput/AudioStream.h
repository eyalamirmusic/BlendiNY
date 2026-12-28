#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <functional>
#include <string>

namespace blendiny::SoundOutput
{
// Called on the audio thread: it must not allocate, lock or block. Both sides have
// the same length.
using RenderStereo =
    std::function<void(eacp::Span<float> left, eacp::Span<float> right)>;

// A stereo stream to an output device. Main thread only.
class AudioStream
{
public:
    virtual ~AudioStream() = default;

    // In Hz. Zero without a device.
    virtual int getPreferredSampleRate() = 0;

    // The rate holds until close(), whatever the device runs at. After a failure
    // nothing is running.
    virtual bool open(int sampleRate, RenderStereo render) = 0;

    // Once this returns, the audio thread is done with the renderer.
    virtual void close() = 0;

    // Call regularly while open, to follow changes of the device. False once the
    // stream is over and needs close().
    virtual bool keepRunning() = 0;

    // The device in use, for people to read.
    virtual std::string getDeviceName() const = 0;
};
} // namespace blendiny::SoundOutput
