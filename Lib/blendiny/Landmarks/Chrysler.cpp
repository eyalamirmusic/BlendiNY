#include "ChryslerCrown.h"
#include "ChryslerEagles.h"
#include "LandmarkEntries.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Landmarks
{
namespace
{
using Shapes::Frontage;
using Shapes::SrgbColour;
using Shapes::StripStyle;
using World::PointXZ;

// The sizes and colours are from districts/chrysler.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto brick = SrgbColour {0xd9, 0xd4, 0xc9};
constexpr auto marble = SrgbColour {0xe5, 0xdf, 0xd2};
constexpr auto paleBrick = SrgbColour {0xf0, 0xec, 0xdf};
constexpr auto friezeBrick = SrgbColour {0xa1, 0x9d, 0x95};
constexpr auto granite = SrgbColour {0x32, 0x35, 0x39};
constexpr auto portalBlack = SrgbColour {0x12, 0x19, 0x1e};
constexpr auto chryslerTerrace = SrgbColour {0x85, 0x85, 0x82};

constexpr auto shopsTop = 5.f;
constexpr auto chryslerPodiumTop = 17.8f;
constexpr auto wingsTop = 66.6f;
constexpr auto firstSetbackTop = 74.1f;
constexpr auto courtsTop = 89.6f;
constexpr auto zigzagTop = 100.8f;
constexpr auto friezeBottom = 111.75f;
constexpr auto friezeTop = 113.9f;
constexpr auto eagleFloor = 210.6f;
constexpr auto chryslerShaftTop = 214.7f;

constexpr auto podiumWest = -30.935f;
constexpr auto podiumEast = 19.365f;
constexpr auto podiumHalfDepth = 30.3f;

constexpr auto barHalfWidth = 13.75f;
constexpr auto barHalfDepth = 8.85f;

constexpr auto shaftHalfWidth = 13.75f;
constexpr auto shaftHalfDepth = 16.325f;

constexpr auto overTheCourtsHalfWidth = 19.05f;

constexpr auto westPortalMiddle = 0.f;
constexpr auto sidePortalMiddle = -8.885f;

// Keeps the foot of a wall that carries on upwards behind the wall below it.
constexpr auto stepBack = 0.03f;

constexpr auto facingEast = eacp::Maths::radians(90.f);
constexpr auto facingNorth = eacp::Maths::radians(180.f);
constexpr auto facingWest = eacp::Maths::radians(270.f);

float lengthOf(const World::Ring& ring, int edge)
{
    auto from = ring[edge];
    auto to = ring[(edge + 1) % ring.size()];
    return std::hypot(to.x - from.x, to.z - from.z);
}

PointXZ outwardsFrom(const World::Ring& ring, int edge)
{
    auto from = ring[edge];
    auto to = ring[(edge + 1) % ring.size()];
    auto length = lengthOf(ring, edge);
    return {(from.z - to.z) / length, (to.x - from.x) / length};
}

World::Ring steppedBack(const World::Ring& ring, int steps)
{
    auto distance = stepBack * (float) steps;
    auto inner = World::Ring {};

    for (auto corner = 0; corner < ring.size(); ++corner)
    {
        auto before = outwardsFrom(ring, (corner + ring.size() - 1) % ring.size());
        auto after = outwardsFrom(ring, corner);
        auto scale = distance / (1.f + before.x * after.x + before.z * after.z);

        inner.add({ring[corner].x - (before.x + after.x) * scale,
                   ring[corner].z - (before.z + after.z) * scale});
    }

    return inner;
}

World::Ring rectangle(float halfWidth, float halfDepth)
{
    return {{-halfWidth, halfDepth},
            {halfWidth, halfDepth},
            {halfWidth, -halfDepth},
            {-halfWidth, -halfDepth}};
}

// Two wings joined by a bar, with a light court on either side of it.
World::Ring wingsAroundCourts(float west, float east, float halfDepth)
{
    return {{west, halfDepth},
            {east, halfDepth},
            {east, barHalfDepth},
            {barHalfWidth, barHalfDepth},
            {barHalfWidth, -barHalfDepth},
            {east, -barHalfDepth},
            {east, -halfDepth},
            {west, -halfDepth},
            {west, -barHalfDepth},
            {-barHalfWidth, -barHalfDepth},
            {-barHalfWidth, barHalfDepth},
            {west, barHalfDepth}};
}

struct Rise
{
    float bottom = 0.f;
    float top = 0.f;
    int firstStorey = 0;
    int storeys = 1;
};

Tier tierOf(World::Ring outline, const Rise& rise, SrgbColour walls)
{
    constexpr auto officeWithSquareWindows = 6;
    constexpr auto plainTint = 17;

    auto tier = Tier {.bottom = rise.bottom,
                      .top = rise.top,
                      .storeys = rise.storeys,
                      .firstStorey = rise.firstStorey,
                      .outline = std::move(outline),
                      .wallColour = walls,
                      .roofColour = chryslerTerrace};
    tier.look.type = officeWithSquareWindows;
    tier.look.tint = plainTint;
    tier.faces.resize(tier.outline.size());

    return tier;
}

Tier withDarkBands(Tier tier)
{
    // A multiple of 3 joins the windows of this type.
    constexpr auto bandedSeed = 53118;

    tier.look.seed = bandedSeed;
    return tier;
}

eacp::Vector<int> equalStrips(int count, int windows)
{
    auto strips = eacp::Vector<int> {};
    strips.resize(count);
    std::ranges::fill(strips, windows);
    return strips;
}

Tier withDarkSpandrels(Tier tier)
{
    constexpr auto bayWidth = 2.23f;

    for (auto edge = 0; edge < tier.outline.size(); ++edge)
    {
        auto bays = std::lround(lengthOf(tier.outline, edge) / bayWidth);
        tier.faces[edge].strips = equalStrips(std::max((int) bays, 1), 1);
    }

    tier.look.strips = StripStyle::darkSpandrels;
    return tier;
}

Tier shops()
{
    constexpr auto wingEast = 30.77f;

    auto tier = tierOf({{podiumWest, podiumHalfDepth},
                        {podiumEast, podiumHalfDepth},
                        {21.87f, 12.5f},
                        {24.13f, 2.22f},
                        {wingEast, -22.1f},
                        {wingEast, -podiumHalfDepth},
                        {podiumWest, -podiumHalfDepth}},
                       {.top = shopsTop},
                       granite);
    tier.groundStoreyHeight = shopsTop;

    for (auto& face: tier.faces)
        face.frontage = Frontage::partyWall;

    for (auto streetSide: {0, 5, 6})
        tier.faces[streetSide].frontage = Frontage::street;

    return tier;
}

Tier marbleStoreys()
{
    constexpr auto halfPortalBay = 5.06f;
    constexpr auto halfNorthPortalBay = 4.02f;

    auto pairs = [](int count) { return Face {.strips = equalStrips(count, 2)}; };

    auto outline =
        World::Ring {{podiumWest, podiumHalfDepth},
                     {sidePortalMiddle - halfPortalBay, podiumHalfDepth},
                     {sidePortalMiddle + halfPortalBay, podiumHalfDepth},
                     {podiumEast, podiumHalfDepth},
                     {21.87f, 12.5f},
                     {24.13f, 2.22f},
                     {30.77f, -22.1f},
                     {30.77f, -podiumHalfDepth},
                     {sidePortalMiddle + halfNorthPortalBay, -podiumHalfDepth},
                     {sidePortalMiddle - halfNorthPortalBay, -podiumHalfDepth},
                     {podiumWest, -podiumHalfDepth},
                     {podiumWest, westPortalMiddle - halfPortalBay},
                     {podiumWest, westPortalMiddle + halfPortalBay}};

    auto tier =
        tierOf(steppedBack(outline, 1), {shopsTop, chryslerPodiumTop, 1, 3}, marble);
    tier.look.strips = StripStyle::marbleSpandrels;
    tier.faces = {pairs(3),
                  {},
                  pairs(5),
                  {},
                  {},
                  {},
                  {},
                  pairs(7),
                  {},
                  pairs(3),
                  pairs(5),
                  {},
                  pairs(5)};

    return tier;
}

Tier wings()
{
    auto outline = World::Ring {{podiumWest, podiumHalfDepth},
                                {podiumEast, podiumHalfDepth},
                                {podiumEast, barHalfDepth},
                                {barHalfWidth, barHalfDepth},
                                {barHalfWidth, -barHalfDepth},
                                {27.02f, -barHalfDepth},
                                {30.77f, -22.1f},
                                {30.77f, -podiumHalfDepth},
                                {podiumWest, -podiumHalfDepth},
                                {podiumWest, -barHalfDepth},
                                {-barHalfWidth, -barHalfDepth},
                                {-barHalfWidth, barHalfDepth},
                                {podiumWest, barHalfDepth}};

    return tierOf(
        steppedBack(outline, 2), {chryslerPodiumTop, wingsTop, 4, 12}, brick);
}

// Blendi's upper wings reach up to a metre further east than the south wing below
// them. Here they end above its wall.
Tier firstSetback()
{
    auto outline = wingsAroundCourts(-28.5f, podiumEast, 24.5f);
    return withDarkSpandrels(
        tierOf(steppedBack(outline, 3), {wingsTop, firstSetbackTop, 16, 2}, brick));
}

Tier secondSetback()
{
    auto outline = wingsAroundCourts(-23.7f, podiumEast, 24.3f);
    return withDarkSpandrels(
        tierOf(steppedBack(outline, 4), {firstSetbackTop, courtsTop, 18, 4}, brick));
}

Tier chryslerShaft()
{
    constexpr auto stripsHalfWidth = 7.05f;

    auto outline = World::Ring {{-shaftHalfWidth, shaftHalfDepth},
                                {-stripsHalfWidth, shaftHalfDepth},
                                {stripsHalfWidth, shaftHalfDepth},
                                {shaftHalfWidth, shaftHalfDepth},
                                {shaftHalfWidth, stripsHalfWidth},
                                {shaftHalfWidth, -stripsHalfWidth},
                                {shaftHalfWidth, -shaftHalfDepth},
                                {stripsHalfWidth, -shaftHalfDepth},
                                {-stripsHalfWidth, -shaftHalfDepth},
                                {-shaftHalfWidth, -shaftHalfDepth},
                                {-shaftHalfWidth, -stripsHalfWidth},
                                {-shaftHalfWidth, stripsHalfWidth}};

    auto tier = tierOf(std::move(outline), {friezeTop, eagleFloor, 29, 28}, brick);

    for (auto middle: {1, 4, 7, 10})
        tier.faces[middle].strips = {2, 2, 2};

    tier.look.strips = StripStyle::ribbedSpandrels;

    return withDarkBands(std::move(tier));
}

eacp::Vector<Tier> tiers()
{
    auto belowTheShaft = rectangle(16.4f, 19.f);

    auto frieze = tierOf(steppedBack(belowTheShaft, 1),
                         {friezeBottom, friezeTop, 28, 1},
                         friezeBrick);

    for (auto& face: frieze.faces)
        face.frontage = Frontage::partyWall;

    return {shops(),
            marbleStoreys(),
            wings(),
            firstSetback(),
            secondSetback(),
            withDarkBands(tierOf(rectangle(overTheCourtsHalfWidth, 21.7f),
                                 {courtsTop, zigzagTop, 22, 3},
                                 brick)),
            withDarkBands(
                tierOf(belowTheShaft, {zigzagTop, friezeBottom, 25, 3}, brick)),
            std::move(frieze),
            chryslerShaft(),
            withDarkBands(
                tierOf(steppedBack(rectangle(shaftHalfWidth, shaftHalfDepth), 1),
                       {eagleFloor, chryslerShaftTop, 57, 1},
                       brick))};
}

Slab chryslerPlate(float middle, float width, float bottom, float top)
{
    auto left = middle - width * 0.5f;
    auto right = middle + width * 0.5f;

    return {.outline = {{left, bottom}, {right, bottom}, {right, top}, {left, top}}};
}

Slab onWall(Slab slab, float wall, float outOfTheWall)
{
    constexpr auto depthInTheWall = 0.1f;

    slab.back = wall - depthInTheWall;
    slab.front = wall + outOfTheWall;
    return slab;
}

void addPortals(eacp::Vector<Solid>& solids)
{
    constexpr auto belowGround = -1.f;
    constexpr auto height = 13.8f;
    constexpr auto width = 8.1f;
    constexpr auto outOfTheWall = 0.08f;

    auto addPortal = [&](Slab slab, float wall, float turn)
    {
        solids.add({.shape = onWall(std::move(slab), wall, outOfTheWall),
                    .colour = portalBlack,
                    .firstTurn = turn});
    };

    addPortal(chryslerPlate(sidePortalMiddle, width, belowGround, height),
              podiumHalfDepth,
              0.f);
    addPortal(chryslerPlate(westPortalMiddle, width, belowGround, height),
              -podiumWest,
              facingWest);
    addPortal(chryslerPlate(-sidePortalMiddle, width, belowGround, shopsTop),
              podiumHalfDepth,
              facingNorth);
}

// The storeys above the courts reach out over them.
void addCeilingsOfCourts(eacp::Vector<Solid>& solids)
{
    constexpr auto intoTheWalls = 0.3f;
    constexpr auto wallFoot = courtsTop - 0.05f;

    auto ceiling = chryslerPlate(
        0.f, 2.f * (barHalfDepth + intoTheWalls), wallFoot - 0.05f, wallFoot);
    ceiling.back = barHalfWidth - intoTheWalls;
    ceiling.front = overTheCourtsHalfWidth;

    solids.add({std::move(ceiling), chryslerTerrace, 2, facingEast});
}

void addRibs(eacp::Vector<Solid>& solids, float wall, float firstTurn)
{
    struct Rib
    {
        float fromMiddle;
        float width;
        float outOfTheWall;
        SrgbColour colour;
    };

    constexpr auto stripSpacing = 4.7f;
    constexpr auto ribs = std::array {Rib {-1.87f, 0.47f, 0.103f, marble},
                                      Rib {0.f, 0.31f, 0.193f, paleBrick},
                                      Rib {1.87f, 0.47f, 0.103f, marble}};

    for (auto strip = -1; strip <= 1; ++strip)
        for (auto& [fromMiddle, width, outOfTheWall, colour]: ribs)
        {
            auto middle = stripSpacing * (float) strip + fromMiddle;
            solids.add({onWall(chryslerPlate(middle, width, friezeTop, eagleFloor),
                               wall,
                               outOfTheWall),
                        colour,
                        2,
                        firstTurn});
        }
}

void addLedge(eacp::Vector<Solid>& solids)
{
    constexpr auto height = 0.49f;
    constexpr auto outOfTheWall = 0.14f;
    constexpr auto aboveTheRoof = 0.005f;
    constexpr auto top = chryslerShaftTop + aboveTheRoof;

    solids.add(
        {onWall(chryslerPlate(
                    0.f, 2.f * (shaftHalfWidth + outOfTheWall), top - height, top),
                shaftHalfDepth,
                outOfTheWall),
         marble,
         2});
    solids.add({onWall(chryslerPlate(0.f, 2.f * shaftHalfDepth, top - height, top),
                       shaftHalfWidth,
                       outOfTheWall),
                marble,
                2,
                facingEast});
}

eacp::Vector<Solid> chryslerTrim()
{
    auto solids = eacp::Vector<Solid> {};
    addPortals(solids);
    addCeilingsOfCourts(solids);
    addRibs(solids, shaftHalfDepth, 0.f);
    addRibs(solids, shaftHalfWidth, facingEast);
    addLedge(solids);

    return solids;
}
} // namespace

Landmark chrysler()
{
    auto landmark = Landmark {.name = "Chrysler Building",
                              .bins = {1036156},
                              .frame = {{117.201f, -3895.242f}, 0.06275f},
                              .tiers = tiers(),
                              .solids = chryslerTrim()};
    addChryslerCrown(landmark);
    addChryslerEagles(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
