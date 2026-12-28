#include "CityView.h"
#include "Offscreen.h"

#include <blendiny/GameData/GameData.h>

#include <eacp/Core/App/App.h>
#include <eacp/Core/Utils/Logging.h>

#include <stdexcept>

using namespace eacp;

namespace
{
struct CityWindow
{
    explicit CityWindow(const Options& options)
        : view(options.camera(), options.walls)
    {
        if (options.noTraffic)
            view.turnTrafficOff();

        if (options.noPeople)
            view.turnPeopleOff();

        if (options.noLens)
            view.turnLensOff();

        view.setControls(window, input);

        if (options.carView)
            view.driveOnceLanded(*options.carView);

        if (options.startsOnFoot())
            view.walk();

        view.focus();
    }

    CityView view;
    Graphics::Window window {view,
                             {.title = "BlendiNY", .width = 1280, .height = 720}};
    Graphics::GameInput input {window};
};

bool logWorldPakSize()
{
    try
    {
        auto worldPak = blendiny::GameData::get("data/world.pak");
        LOG("data/world.pak: ", worldPak.size(), " bytes");
        return true;
    }
    catch (const std::runtime_error& error)
    {
        LOG("BlendiNY cannot start: ", error.what());
        return false;
    }
}
} // namespace

int main(int argc, char* argv[])
{
    auto options = Options {};

    if (auto exitCode = parseOptions(argc, argv, options))
        return *exitCode;

    if (!logWorldPakSize())
        return 1;

    if (!options.snapshot.empty())
        return saveSnapshot(options);

    if (options.measure)
        return measureFrames(options);

    Apps::setCommandLineArgs(argc, argv);
    return Apps::run<CityWindow>(options);
}
