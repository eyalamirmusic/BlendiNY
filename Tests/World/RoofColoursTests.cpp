#include "Common.h"

#include <blendiny/World/CityPlan.h>
#include <blendiny/World/RoofColours.h>
#include <blendiny/World/TileArchive.h>

#include <array>
#include <set>

using namespace nano;
using namespace blendiny;

namespace RoofColoursTests
{
constexpr auto handMadeSurvey = std::array<std::uint8_t, 32> {
    'R',  'C',  'F',  '1',  3,   0,   0,   0, // Header
    0x41, 0x42, 0x0f, 0x00, 200, 150, 100, 31 << 3, // BIN 1000001
    0x42, 0x42, 0x0f, 0x00, 10,  20,  30,  10 << 3, // BIN 1000002
    0x43, 0x42, 0x0f, 0x00, 40,  50,  60,  (9 << 3) + 7}; // BIN 1000003

std::string errorFromSurvey(GameData::Bytes survey)
{
    return WorldTests::errorFrom([&] { World::RoofColours {survey}; });
}

int countWithColour(const World::RoofColours& colours, const std::set<int>& bins)
{
    auto count = 0;

    for (auto bin: bins)
        count += colours.find(bin) ? 1 : 0;

    return count;
}

auto tHandMade = test("RoofColours/readsUsableEntries") = []
{
    auto colours = World::RoofColours {handMadeSurvey};

    check(colours.size() == 2);
    check(colours.find(1000001) == World::RoofColour {200, 150, 100, 31});
    check(colours.find(1000002) == World::RoofColour {10, 20, 30, 10});
};

auto tLowConfidence = test("RoofColours/lowConfidenceEntriesHaveNoColour") = []
{ check(!World::RoofColours {handMadeSurvey}.find(1000003)); };

auto tUnknownBin = test("RoofColours/unknownBinHasNoColour") = []
{
    auto colours = World::RoofColours {handMadeSurvey};

    check(!colours.find(1000004));
    check(!colours.find(0));
    check(!colours.find(-1));
};

auto tMalformed = test("RoofColours/malformedSurveyIsAnError") = []
{
    auto* data = handMadeSurvey.data();
    auto size = (int) handMadeSurvey.size();

    check(errorFromSurvey({data, 7}) == "roof-color.bin is truncated");
    check(errorFromSurvey({data + 8, size - 8})
          == "roof-color.bin does not start with RCF1");
    check(errorFromSurvey({data, size - 1})
          == "roof-color.bin's size does not match its count");
    check(errorFromSurvey({data, size - 8})
          == "roof-color.bin's size does not match its count");

    auto hugeCount = handMadeSurvey;
    hugeCount[7] = 0xff;
    check(errorFromSurvey(hugeCount)
          == "roof-color.bin's size does not match its count");
};

auto tEmbedded = test("RoofColours/embeddedSurveyIsWhole") = []
{
    auto colours = World::RoofColours::embedded();

    check(colours.size() == 40702);
    check(colours.find(1000002) == World::RoofColour {188, 183, 177, 26});
};

auto tCoverage = test("RoofColours/coversMostOfTheCity") = []
{
    auto colours = World::RoofColours::embedded();
    auto tileBins = std::set<int> {};

    for (auto& tile: World::TileArchive::embedded().loadAll())
        for (auto& building: tile.buildings)
            tileBins.insert(building.bin);

    auto sohoBins = std::set<int> {};

    for (auto& [bin, footprint]: World::CityPlan::embedded().sohoFootprints)
        sohoBins.insert(bin);

    check((int) tileBins.size() == 44837);
    check(countWithColour(colours, tileBins) == 40387);

    check((int) sohoBins.size() == 330);
    check(countWithColour(colours, sohoBins) == 313);
};
} // namespace RoofColoursTests
