#include <blendiny/GameData/GameData.h>

#include <NanoTest/NanoTest.h>

#include <stdexcept>

using namespace nano;
using namespace blendiny;

auto tWorldPakSize = test("GameData/worldPakIsEmbeddedWhole") = []
{
    constexpr auto pinnedWorldPakSize = std::size_t {20148447};

    check(GameData::get("data/world.pak").size() == pinnedWorldPakSize);
};

auto tNotices = test("GameData/blendisNoticesAreEmbedded") = []
{
    check(!GameData::get("LICENSE").empty());
    check(!GameData::get("NOTICES.md").empty());
    check(!GameData::get("ASSET_NOTICES.json").empty());
};

auto tViews = test("GameData/returnsAViewNotACopy") = []
{ check(GameData::get("LICENSE").data() == GameData::get("LICENSE").data()); };

auto tUnknownName = test("GameData/unknownNameIsNamedInTheError") = []
{
    auto message = std::string {};

    try
    {
        GameData::get("data/missing.pak");
    }
    catch (const std::runtime_error& error)
    {
        message = error.what();
    }

    check(message
          == "no game data named 'data/missing.pak' is embedded in this build");
};
