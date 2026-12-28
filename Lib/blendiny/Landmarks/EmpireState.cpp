#include "EmpireStateCrown.h"
#include "LandmarkEntries.h"
#include "SteppedTier.h"

namespace blendiny::Landmarks
{
namespace
{
using Shapes::Frontage;
using Shapes::SrgbColour;

// The sizes, strips and colours are from districts/empire.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto serviceWingStone = SrgbColour {0x91, 0x86, 0x7d};
constexpr auto terrace = SrgbColour {0x89, 0x88, 0x84};

constexpr auto podiumCentre = World::PointXZ {10.31f, 0.f};
constexpr auto towerCentre = World::PointXZ {10.31f, 1.42f};

constexpr auto firstTowerFloor = 6;
constexpr auto podiumTop = 22.3f;

float heightOfFloor(int floor)
{
    constexpr auto storeyHeight = 3.7218f;
    return podiumTop + storeyHeight * (float) (floor - firstTowerFloor);
}

Tier inStone(Tier tier, SrgbColour stone)
{
    constexpr auto olderOffice = 4;
    constexpr auto limestoneTint = 17;

    tier.look.type = olderOffice;
    tier.look.tint = limestoneTint;
    tier.look.strips = Shapes::StripStyle::redFrames;
    tier.wallColour = stone;
    tier.roofColour = terrace;

    return tier;
}

Tier podium()
{
    constexpr auto shopFrontHeight = 5.18f;
    constexpr auto halfWidth = 64.215f;
    constexpr auto halfDepth = 29.19f;

    auto tier = steppedTier(podiumCentre,
                            {{halfWidth, halfDepth, "222222222222222222222"}},
                            "222222222");
    tier.top = podiumTop;
    tier.storeys = firstTowerFloor - 1;
    tier.groundStoreyHeight = shopFrontHeight;

    for (auto& face: tier.faces)
        face.frontage = Frontage::street;

    auto& west = tier.faces.back();
    west = {.frontage = Frontage::partyWall};

    return inStone(std::move(tier), empireStateLimestone);
}

Tier serviceWing()
{
    constexpr auto centre = World::PointXZ {-64.215f, 14.89f};
    constexpr auto halfWidth = 10.305f;
    constexpr auto halfDepth = 11.12f;

    auto tier = steppedTier(centre, {{halfWidth, halfDepth, ""}}, "");
    tier.top = 12.46f;
    tier.storeys = 3;
    tier.groundStoreyHeight = 4.15f;

    for (auto& face: tier.faces)
        face.frontage = Frontage::partyWall;

    return inStone(std::move(tier), serviceWingStone);
}

Tier towerTier(int firstFloor,
               int endFloor,
               const eacp::Vector<Block>& blocks,
               std::string_view endStrips)
{
    auto tier = steppedTier(towerCentre, blocks, endStrips);
    tier.bottom = heightOfFloor(firstFloor);
    tier.top = heightOfFloor(endFloor);
    tier.storeys = endFloor - firstFloor;
    tier.firstStorey = firstFloor - 1;

    return inStone(std::move(tier), empireStateLimestone);
}
} // namespace

Landmark empireState()
{
    constexpr auto centreBlock = Block {10.f, 16.05f, "222"};
    auto [solids, thinBars] = empireStateCrown();

    return {
        .name = "Empire State Building",
        .bins = {1015862},
        .frame = {{-436.398f, -3127.529f}, 0.06327f},
        .tiers =
            {podium(),
             serviceWing(),
             towerTier(
                 6,
                 21,
                 {centreBlock, {32.75f, 23.05f, "211211"}, {45.5f, 20.575f, "22"}},
                 "122222221"),
             towerTier(
                 21, 25, {centreBlock, {32.75f, 23.05f, "211211"}}, "111121111"),
             towerTier(25,
                       30,
                       {centreBlock, {28.2f, 20.575f, "232"}, {32.75f, 19.3f, "2"}},
                       "2222222"),
             towerTier(30, 72, {centreBlock, {28.2f, 20.575f, "232"}}, "2222222"),
             towerTier(72, 81, {centreBlock, {25.4f, 17.9f, "232"}}, "122221"),
             towerTier(81, 85, {centreBlock, {21.2f, 16.05f, "121"}}, "12221"),
             towerTier(85, 86, {{17.8f, 12.f, "11111"}}, "1111")},
        .solidsAxis = towerCentre,
        .solids = std::move(solids),
        .thinBars = std::move(thinBars)};
}
} // namespace blendiny::Landmarks
