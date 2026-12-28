#include "Offscreen.h"

#include "CityView.h"

#include <eacp/Core/App/App.h>
#include <eacp/Core/Utils/Logging.h>

#include <string_view>

using namespace eacp;

namespace
{
void applyOptions(CityView& view, const Options& options)
{
    if (options.noShadows)
        view.turnShadowsOff();

    if (options.noLens)
        view.turnLensOff();

    if (options.creditsScroll)
        view.showCredits(*options.creditsScroll);

    view.setBounds({0.f, 0.f, (float) options.width, (float) options.height});
    view.resized();
}

void finishLoading(CityView& view, const Options& options)
{
    if (options.noTraffic)
        view.turnTrafficOff();

    if (options.noPeople)
        view.turnPeopleOff();

    if (options.carView)
        view.driveOnceLanded(*options.carView);

    if (options.startsOnFoot())
        view.walk();

    view.finishLoading();
    view.simulateTraffic(options.trafficSeconds);
}

Graphics::Image renderOnce(CityView& view)
{
    constexpr auto pixelsPerPoint = 1.f;
    return view.renderToImage(pixelsPerPoint);
}

// A fixed number of frames, so that the picture stays the same.
Time::Samples measureTraffic(CityView& view)
{
    constexpr auto numFrames = 240;
    constexpr auto framesPerSecond = 60.0;
    auto samples = Time::Samples {};

    for (auto frame = 0; frame < numFrames; ++frame)
    {
        auto stopwatch = Time::Stopwatch {};
        view.advanceTraffic(1.0 / framesPerSecond);
        samples.add(stopwatch.elapsedMilliseconds());
    }

    return samples;
}

void measureView(CityView& view, std::string_view name, const Options& options)
{
    constexpr auto warmUpFrames = 10;
    auto traffic = measureTraffic(view);

    for (auto frame = 0; frame < warmUpFrames; ++frame)
        renderOnce(view);

    auto frames = Time::Samples {};
    auto recording = Time::Samples {};
    auto gpu = Time::Samples {};
    auto total = Time::Stopwatch {};

    while (total.elapsedMilliseconds() < options.measuredSeconds * 1000.f)
    {
        auto stopwatch = Time::Stopwatch {};
        renderOnce(view);
        frames.add(stopwatch.elapsedMilliseconds());
        recording.add(view.lastRecordingMilliseconds());
        gpu.add(GPU::Device::shared().lastFrameTimings().milliseconds);
    }

    LOG(name,
        " at ",
        options.width,
        "x",
        options.height,
        ": ",
        view.describeLastFrame());
    LOG("  GPU: ", gpu.describe());
    LOG("  recording on the CPU: ", recording.describe());
    LOG("  moving the traffic, at 60 frames a second: ", traffic.describe());
    LOG("  whole frame, read back included: ", frames.describe());
}
} // namespace

int saveSnapshot(const Options& options)
{
    auto exitCode = 1;

    auto render = [&]
    {
        auto view = CityView {options.camera(), options.walls};
        applyOptions(view, options);
        finishLoading(view, options);

        auto image = renderOnce(view);

        if (!image.isValid())
        {
            LOG("The snapshot could not be rendered");
            return;
        }

        image.save(options.snapshot);
        LOG(options.snapshot.str(), ": ", view.describeLastFrame());
        exitCode = 0;
    };

    Apps::run(render);
    return exitCode;
}

int measureFrames(const Options& options)
{
    auto measure = [&]
    {
        auto view = CityView {options.camera(), options.walls};
        applyOptions(view, options);
        finishLoading(view, options);

        auto stopwatch = Time::Stopwatch {};
        renderOnce(view);
        LOG("The first frame took ", stopwatch.elapsedMilliseconds(), " ms");

        measureView(view, "Start view", options);

        if (options.carView)
            return;

        auto street = options;
        street.x = 0.f;
        street.z = 0.f;
        street.eyeHeight = 1.7f;
        street.pitchDegrees = 0.f;
        view.setCamera(street.camera());
        view.simulateTraffic(options.trafficSeconds);
        measureView(view, "Street level", options);
    };

    return Apps::run(measure);
}
