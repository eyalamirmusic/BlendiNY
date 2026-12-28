#include "LandmarkEntries.h"
#include "PennSite.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/penn.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace PennTwo
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

constexpr auto snow = SrgbColour {0xed, 0xec, 0xe8};
constexpr auto silver = SrgbColour {0xc1, 0xc4, 0xc5};
constexpr auto roofSteel = SrgbColour {0x92, 0x98, 0x9f};
constexpr auto iron = SrgbColour {0x36, 0x36, 0x38};
constexpr auto dark = SrgbColour {0x19, 0x1e, 0x24};
constexpr auto bronze = SrgbColour {0x7a, 0x5c, 0x3b};
constexpr auto lobbyGlass = SrgbColour {0x33, 0x41, 0x54};

// Below the pavement, which is level here.
constexpr auto foot = -0.6f;

constexpr auto slabWidth = 107.54f;
constexpr auto slabDepth = 42.252f;
constexpr auto slabTop = 126.346f;

constexpr auto podiumWidth = 131.06f;
constexpr auto podiumDepth = 21.179f;
constexpr auto podiumBottom = 15.24f;
constexpr auto podiumTop = 33.6f;

constexpr auto entranceMiddle = 25.197f;
constexpr auto entranceWidth = 17.997f;
constexpr auto entranceFront = 1.2f;

// Of each pair of slanted columns that meet on the pavement.
constexpr auto columnFeet = std::array {-36.627f, -12.209f, 12.209f, 36.627f};
constexpr auto columnFootZ = 4.779f;

Solid block(SrgbColour colour, const Vec3& middle, const Vec3& size)
{
    return {.shape = box(middle, size), .colour = colour};
}

Solid standing(SrgbColour colour, float across, float width, float top, float front)
{
    constexpr auto insideSlab = -0.1f;

    return block(colour,
                 {across, (foot + top) * 0.5f, (insideSlab + front) * 0.5f},
                 {width, top - foot, front - insideSlab});
}

World::Ring stationEntrance()
{
    return Towers::centredBlock({-60.742f, 3.719f}, 8.6f, 32.762f);
}

eacp::Vector<Tier> glassParts()
{
    auto slab =
        Towers::Stack {.look = Towers::glassWalls(3), .storeys = {3.762f, 6.1f}};
    slab.add(Towers::block(-slabWidth * 0.5f, -slabDepth, slabWidth * 0.5f, 0.f),
             0.f,
             slabTop);
    slab.add(stationEntrance(), 0.f, 6.174f);

    auto podium = Towers::Stack {.look = slab.look, .storeys = {9.18f, 9.18f}};
    podium.add(
        Towers::block(-podiumWidth * 0.5f, 0.f, podiumWidth * 0.5f, podiumDepth),
        podiumBottom,
        podiumTop);

    slab.tiers.addFrom(podium.tiers);
    return std::move(slab.tiers);
}

// The frames round the open floors for machines, at the foot and the top.
void addMachineFloors(eacp::Vector<Solid>& solids)
{
    constexpr auto middleZ = -slabDepth * 0.5f;

    for (auto height: {37.104f, 43.247f, 119.751f, 125.844f})
        solids.add(
            block(silver, {0.f, height, middleZ}, {107.912f, 0.422f, 42.889f}));

    for (auto height: {40.24f, 122.55f})
    {
        for (auto end: {-1.f, 1.f})
            for (auto post = 0; post <= 11; ++post)
                solids.add(block(silver,
                                 {end * 53.816f, height, -3.831f * (float) post},
                                 {0.86f, 6.1f, 0.72f}));

        for (auto face: {0.089f, -42.448f})
            for (auto post = -12; post <= 12; ++post)
                solids.add(block(silver,
                                 {4.454f * (float) post, height, face},
                                 {0.71f, 6.1f, 0.79f}));
    }
}

void addSlabRoof(eacp::Vector<Solid>& solids)
{
    solids.add(
        block(silver, {0.f, 126.433f, -21.124f}, {107.621f, 0.631f, 42.586f}));
    solids.add(block(roofSteel, {1.72f, 129.2f, -21.38f}, {48.65f, 5.58f, 12.921f}));

    for (auto unit = -6; unit <= 6; ++unit)
        solids.add(block(roofSteel,
                         {6.744f * (float) unit, 127.44f, -36.592f},
                         {4.388f, 1.482f, 3.36f}));
}

// A round column that leans sideways, from below the pavement into the podium.
Solid slantedColumn(float footX, float side)
{
    constexpr auto numEdges = 16;
    constexpr auto radius = 0.478f;

    auto pavement = Vec3 {footX, -0.216f, columnFootZ};
    auto top = Vec3 {footX + side * 4.882f, 14.94f, 5.408f};
    auto rise = top.y - pavement.y;
    auto start = pavement + (pavement - top) * ((pavement.y - foot) / rise);

    auto along = eacp::Maths::normalize(top - start);
    auto acrossIt = Vec3 {0.f, 0.f, 1.f};
    auto outwards = eacp::Maths::normalize(acrossIt - along * dot(along, acrossIt));
    auto upwards = cross(outwards, along);

    auto column =
        Sweep {.path = {{.at = start, .upwards = upwards, .outwards = outwards},
                        {.at = top, .upwards = upwards, .outwards = outwards}}};

    for (auto edge = 0; edge < numEdges; ++edge)
    {
        auto turn = eacp::Maths::twoPi * (float) edge / (float) numEdges;
        column.section.add({.upwards = std::sin(turn) * radius,
                            .outwards = std::cos(turn) * radius});
    }

    return {.shape = std::move(column), .colour = snow};
}

void addPodium(eacp::Vector<Solid>& solids)
{
    // Closes the podium below.
    solids.add(block(snow, {0.f, 15.111f, 10.428f}, {131.29f, 0.669f, 22.11f}));
    solids.add(block(roofSteel,
                     {0.f, podiumTop, podiumDepth * 0.5f},
                     {podiumWidth + 0.1f, 0.1f, podiumDepth + 0.1f}));

    for (auto height: {15.841f, 23.938f, 31.399f, 33.565f})
        solids.add(block(dark, {0.f, height, 10.853f}, {131.41f, 0.243f, 21.372f}));

    for (auto footX: columnFeet)
        for (auto side: {-1.f, 1.f})
            solids.add(slantedColumn(footX, side));
}

void addEntrances(eacp::Vector<Solid>& solids)
{
    for (auto side: {-1.f, 1.f})
    {
        auto across = side * entranceMiddle;
        solids.add(standing(iron, across, entranceWidth, 13.315f, 0.7f));
        solids.add(standing(bronze, across, 16.311f, 11.183f, 1.1f));
        solids.add(standing(lobbyGlass, across, 15.449f, 10.823f, entranceFront));
    }

    solids.add(standing(dark, 0.f, 23.48f, 3.1f, 0.3f));
    solids.add(block(roofSteel, {-60.742f, 6.174f, 3.719f}, {8.8f, 0.3f, 32.962f}));
}

eacp::Vector<World::Ring> streetWalls()
{
    constexpr auto halfFoot = 0.65f;

    auto walls = eacp::Vector<World::Ring> {
        Towers::block(-slabWidth * 0.5f, -slabDepth, slabWidth * 0.5f, 0.3f),
        stationEntrance()};

    for (auto side: {-1.f, 1.f})
        walls.add(Towers::centredBlock(
            {side * entranceMiddle, 0.f}, entranceWidth, 2.f * entranceFront));

    for (auto footX: columnFeet)
        walls.add(Towers::centredBlock(
            {footX, columnFootZ}, 2.f * halfFoot, 2.f * halfFoot));

    return walls;
}
} // namespace
} // namespace PennTwo

// Its z points at Seventh Avenue, and its x uptown. The old lobby in front of the
// slab and the station entrance at its corner are buildings of their own in the
// city's data.
Landmark pennTwo()
{
    auto landmark = Landmark {};
    landmark.name = "Penn 2";
    landmark.bins = {1083026, 1090090, 1086079};
    landmark.frame = onPennSite({{141.63f, -0.378f}, eacp::Maths::halfPi});
    landmark.tiers = PennTwo::glassParts();
    landmark.streetWalls = PennTwo::streetWalls();

    PennTwo::addMachineFloors(landmark.solids);
    PennTwo::addSlabRoof(landmark.solids);
    PennTwo::addPodium(landmark.solids);
    PennTwo::addEntrances(landmark.solids);

    return landmark;
}
} // namespace blendiny::Landmarks
