#include <blendiny/GameData/GameData.h>

#include <eacp/Core/Utils/Logging.h>
#include <eacp/GPU/GPU.h>

#include <stdexcept>

using namespace eacp;

namespace
{
constexpr auto skyColor = Graphics::Color {0.53f, 0.70f, 0.86f};

struct CityView final : GPU::GPUView
{
    void render(GPU::Frame& frame) override
    {
        auto pass = frame.beginPass({skyColor});
    }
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

int main()
{
    if (!logWorldPakSize())
        return 1;

    return Graphics::runWindowedApp<CityView>(
        {.title = "BlendiNY", .width = 1280, .height = 720});
}
