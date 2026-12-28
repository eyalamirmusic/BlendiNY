#include "DeviceStream.h"

#include <MakeASound/Devices/Engine.h>
#include <MakeASound/Realtime/ScopedNoDenormals.h>

#include <utility>

namespace blendiny::SoundOutput
{
namespace
{
constexpr auto numChannels = 2;
constexpr auto blockSize = 512;

// No device has this id, so MakeASound opens whichever is the system's default and
// follows it. With a real id the stream would stay on that device.
constexpr auto systemDefaultId = -1;

class StereoProcessor final : public MakeASound::Processor
{
public:
    void setSource(int sampleRateToUse, RenderStereo renderToUse)
    {
        sampleRate = sampleRateToUse;
        render = std::move(renderToUse);
    }

    // At another rate the sound would have the wrong pitch.
    bool isAtRightRate() const noexcept { return atRightRate; }

    MakeASound::BusLayout getBusLayout() const override
    {
        return MakeASound::BusLayout::stereoOut(numChannels);
    }

    void prepare(const MakeASound::ProcessSpec& spec) override
    {
        atRightRate = spec.sampleRate == sampleRate;
    }

    void process(MakeASound::ProcessContext& context) noexcept override
    {
        if (!atRightRate)
            return;

        auto noDenormals = MakeASound::ScopedNoDenormals();
        auto& output = context.mainOutput();
        auto numSamples = output.getNumSamples();

        render({output.getChannelPointer(0), numSamples},
               {output.getChannelPointer(1), numSamples});
    }

private:
    int sampleRate = 0;
    RenderStereo render;
    bool atRightRate = false;
};

class DeviceStream final : public AudioStream
{
public:
    // Recovery in MakeASound restarts the audio thread at any time, but between
    // close() and open() the renderer belongs to the main thread.
    DeviceStream() { devices.setAutoRecover(false); }

    explicit DeviceStream(MakeASound::Backend backend)
        : DeviceStream()
    {
        devices.setBackend(backend);
    }

    int getPreferredSampleRate() override
    {
        auto config = devices.getDefaultOutputConfig();
        return config.output ? config.sampleRate : 0;
    }

    bool open(int sampleRate, RenderStereo render) override
    {
        close();

        auto config = devices.getDefaultOutputConfig();

        if (!config.output)
            return false;

        deviceName = config.output->device.name;

        config.output->device.id = systemDefaultId;
        config.output->device.outputChannels = numChannels;
        config.output->nChannels = numChannels;
        config.output->firstChannel = 0;
        config.sampleRate = sampleRate;
        config.maxBlockSize = blockSize;

        processor.setSource(sampleRate, std::move(render));

        if (hasStarted(engine.start(config, processor)))
            return true;

        close();
        return false;
    }

    void close() override
    {
        engine.stop();
        devices.drainNotifications();
        deviceName.clear();
    }

    bool keepRunning() override
    {
        using MakeASound::DeviceNotification;

        if (devices.drainNotifications().contains(DeviceNotification::Rerouted))
            deviceName = devices.getDefaultOutputDevice().name;

        if (engine.takeRestartRequest())
            return hasStarted(engine.restart());

        return engine.isRunning();
    }

    std::string getDeviceName() const override { return deviceName; }

private:
    bool hasStarted(MakeASound::Error error) const
    {
        return error == MakeASound::Error::NoError && processor.isAtRightRate();
    }

    StereoProcessor processor;
    MakeASound::DeviceManager devices;
    MakeASound::Engine engine {devices};
    std::string deviceName;
};
} // namespace

eacp::OwningPointer<AudioStream> makeDeviceStream()
{
    return EA::makeOwned<DeviceStream>();
}

eacp::OwningPointer<AudioStream> makeSimulatedStream()
{
    return EA::makeOwned<DeviceStream>(MakeASound::Backend::Null);
}
} // namespace blendiny::SoundOutput
