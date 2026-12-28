#include "NaturalHistory.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>
#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.

// The front of the middle block. Below, z is metres before it and x is towards
// Central Park West from the middle.
constexpr auto porchWall = -84.21f;

constexpr auto carriagewayHalfWidth = 8.31f;
constexpr auto doors = 5.82f;
constexpr auto archFront = 11.6f;
constexpr auto archHalfWidth = 9.5f;
constexpr auto porchHalfWidth = 16.f;

constexpr auto stairsStart = 10.5f;
constexpr auto stairsLength = 10.5f;
constexpr auto stairsHalfWidth = 2.66f;
constexpr auto stairsTop = 9.23f;
constexpr auto stairsRise = 6.891f;

// Their middle, at the top. They spread towards the street.
constexpr auto stairsAcross = 11.83f;
constexpr auto stairsSpread = 1.15f;

// Over both edges of the stairs.
constexpr auto parapetHalfWidth = 0.23f;

void addWallAbove(eacp::Vector<Solid>& solids)
{
    for (auto side: {-1.f, 1.f})
        for (auto column: {3.f, 4.f})
            addWindow(
                solids,
                {{side * column * 3.226f, 10.31f, 0.03f}, 2.856f, 2.942f, true});

    for (auto column = -4; column <= 4; ++column)
    {
        auto x = (float) column * 3.226f;
        addWindow(solids, {{x, 17.72f, 0.03f}, 2.148f, 3.891f, false, redStone});
        addWindow(solids, {{x, 22.92f, 0.03f}, 2.148f, 3.891f, false, redStone});
        addWindow(solids, {{x, 28.21f, 0.03f}, 2.148f, 2.419f, false, redStone});
    }

    for (auto height: {15.23f, 25.19f, 31.45f})
        addBox(solids, {0.f, height, 0.122f}, {37.52f, 0.48f, 0.579f}, sandstone);
}

// Seven arched windows over the carriageway.
void addLoggia(eacp::Vector<Solid>& solids)
{
    constexpr auto floor = 9.24f;
    constexpr auto wall = 4.4f;
    constexpr auto windowWidth = 3.382f;
    constexpr auto windowTop = 13.98f;

    addBox(solids, {0.f, 11.7f, wall * 0.5f}, {29.2f, 5.2f, wall}, sandstone);
    addBox(solids, {0.f, 14.49f, 2.793f}, {31.023f, 0.819f, 5.629f}, sandstone);

    for (auto bay = -3; bay <= 3; ++bay)
    {
        auto x = 4.16f * (float) bay;
        auto window = Panel {.across = x,
                             .foot = floor,
                             .width = windowWidth,
                             .height = windowTop - floor,
                             .wall = wall,
                             .proud = 0.12f,
                             .rise = {},
                             .steps = 12};
        auto frame = window;
        frame.width += 0.5f;
        frame.height += 0.25f;
        frame.proud = 0.09f;

        solids.add({.shape = archedPanel(frame), .colour = redStone});
        solids.add({.shape = archedPanel(window), .colour = glass});
        addBox(solids, {x, 12.2f, wall + 0.1f}, {windowWidth, 0.169f, 0.2f}, bronze);

        for (auto bar: {-0.7f, 0.7f})
            addBox(solids,
                   {x + bar, 10.75f, wall + 0.09f},
                   {0.105f, 3.f, 0.18f},
                   bronze);
    }

    for (auto pier = -4; pier <= 3; ++pier)
        addBox(solids,
               {4.16f * ((float) pier + 0.5f), 10.93f, wall + 0.12f},
               {0.42f, 3.6f, 0.44f},
               sandstone);
}

void addCarriageway(eacp::Vector<Solid>& solids)
{
    constexpr auto brass = Shapes::SrgbColour {0xac, 0x87, 0x56};
    constexpr auto letterStone = Shapes::SrgbColour {0xbb, 0x95, 0x82};
    constexpr auto archBack = 9.26f;
    constexpr auto archRadius = 9.86f;
    constexpr auto archMiddle = -1.925f;
    constexpr auto numEdges = 24;

    addBox(solids, {0.f, 8.883f, 7.442f}, {32.16f, 0.714f, 6.31f}, sandstone);
    solids.add(Towers::blockBetween({0.f, doors * 0.5f + 1.f},
                                    2.f * carriagewayHalfWidth + 0.1f,
                                    doors - 2.f,
                                    belowTheGround,
                                    8.7f,
                                    glass));

    for (auto bar = -3; bar <= 3; ++bar)
        addBox(solids,
               {(float) bar * 2.214f, 4.6f, 5.86f},
               {0.124f, 7.6f, 0.2f},
               bronze);

    for (auto height: {4.32f, 5.618f, 6.916f})
        addBox(solids, {0.f, height, 5.86f}, {16.6f, 0.126f, 0.17f}, brass);

    auto arch = Archway {.left = -archHalfWidth,
                         .right = archHalfWidth,
                         .foot = belowTheGround,
                         .top = 9.f,
                         .curve = {},
                         .back = archBack,
                         .front = archFront};
    auto halfTurn = std::asin(carriagewayHalfWidth / archRadius);

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto turn = halfTurn * (2.f * (float) edge / (float) numEdges - 1.f);
        arch.curve.add(
            {archRadius * std::sin(turn), archMiddle + archRadius * std::cos(turn)});
    }

    solids.add({.shape = std::move(arch), .colour = sandstone});
    addBox(solids, {0.f, 9.633f, 10.43f}, {16.131f, 1.37f, 2.4f}, sandstone);
    addBox(solids, {0.f, 9.8f, 11.62f}, {15.804f, 0.88f, 0.1f}, letterStone);
}

// The smooth wall under a parapet, whose top is `across` from the middle.
void addStairsFlank(eacp::Vector<Solid>& solids, float side, float across)
{
    static constexpr auto halfWidth = 0.2f;
    constexpr auto stairsBottom = stairsTop - stairsRise;

    auto planUpTo = [&](float share)
    {
        auto spread = stairsSpread * share;
        auto end = stairsStart + stairsLength * share;
        return Towers::wound({{side * (across - halfWidth), stairsStart},
                              {side * (across + halfWidth), stairsStart},
                              {side * (across + halfWidth + spread), end},
                              {side * (across - halfWidth + spread), end}});
    };

    auto foot = planUpTo(1.f);
    solids.add({.shape = Frustum {.bottom = belowTheGround,
                                  .top = stairsBottom,
                                  .lower = foot,
                                  .upper = foot},
                .colour = sandstone});
    solids.add({.shape = Frustum {.bottom = stairsBottom,
                                  .top = stairsTop - 0.1f,
                                  .lower = foot,
                                  .upper = planUpTo(0.01f)},
                .colour = sandstone});
}

// One of the two flights down to 77th Street.
void addStairs(eacp::Vector<Solid>& solids, float side)
{
    constexpr auto numSteps = 36;
    constexpr auto parapetFoot = 0.62f;
    constexpr auto parapetTop = 0.62f;
    constexpr auto stepStone = Shapes::SrgbColour {0xba, 0x93, 0x80};

    for (auto step = 0; step < numSteps; ++step)
    {
        auto share = (float) step / (float) numSteps;
        auto depth = stairsLength / (float) numSteps;

        solids.add(
            Towers::blockBetween({side * (stairsAcross + share * stairsSpread),
                                  stairsStart + ((float) step + 0.5f) * depth},
                                 2.f * stairsHalfWidth,
                                 depth + 0.016f,
                                 belowTheGround,
                                 stairsTop - stairsRise * share,
                                 stepStone));
    }

    auto length = std::hypot(stairsLength, stairsRise);
    auto upwards =
        eacp::Maths::Vec3 {0.f, stairsLength / length, stairsRise / length};

    for (auto edge: {-1.f, 1.f})
    {
        auto across = stairsAcross + edge * stairsHalfWidth;
        auto handrail = stairsTop + 0.5f;

        auto parapet = Sweep {.section = {{-parapetFoot, -parapetHalfWidth, {}},
                                          {-parapetFoot, parapetHalfWidth, {}},
                                          {parapetTop, parapetHalfWidth, {}},
                                          {parapetTop, -parapetHalfWidth, {}}},
                              .path = {{{side * across, handrail, stairsStart},
                                        upwards,
                                        {-1.f, 0.f, 0.f},
                                        1.f},
                                       {{side * (across + stairsSpread),
                                         handrail - stairsRise,
                                         stairsStart + stairsLength},
                                        upwards,
                                        {-1.f, 0.f, 0.f},
                                        1.f}},
                              .isRing = false};
        solids.add({.shape = std::move(parapet), .colour = sandstone});
        addStairsFlank(solids, side, across);
    }
}

void addPorchWalls(Landmark& landmark, const Frame& porch)
{
    auto addStreetWall = [&](const World::Ring& ring)
    {
        auto& wall = landmark.streetWalls.create();

        for (auto corner: ring)
            wall.add(porch.toWorld(corner));
    };

    addStreetWall(Towers::block(-porchHalfWidth, 0.f, porchHalfWidth, doors));

    for (auto side: {-1.f, 1.f})
    {
        auto middle = side * (carriagewayHalfWidth + porchHalfWidth) * 0.5f;
        addStreetWall(Towers::centredBlock({middle, stairsStart * 0.5f},
                                           porchHalfWidth - carriagewayHalfWidth,
                                           stairsStart));

        // The arch before it.
        auto archMiddle = side * (carriagewayHalfWidth + archHalfWidth) * 0.5f;
        addStreetWall(Towers::centredBlock({archMiddle, archFront * 0.5f},
                                           archHalfWidth - carriagewayHalfWidth,
                                           archFront));

        auto inner = stairsAcross - stairsHalfWidth - parapetHalfWidth;
        auto outer = stairsAcross + stairsHalfWidth + parapetHalfWidth;
        auto end = stairsStart + stairsLength;
        addStreetWall({{side * inner, stairsStart},
                       {side * outer, stairsStart},
                       {side * (outer + stairsSpread), end},
                       {side * (inner + stairsSpread), end}});
    }
}
} // namespace

void addSouthPorch(Landmark& landmark)
{
    auto place = Frame {{porchWall, southAxis}, eacp::Maths::radians(-90.f)};
    auto porch = SolidGroup {};
    porch.places.add(place);

    addWallAbove(porch.solids);
    addLoggia(porch.solids);
    addCarriageway(porch.solids);

    for (auto side: {-1.f, 1.f})
    {
        auto middle = side * (carriagewayHalfWidth + porchHalfWidth) * 0.5f;
        porch.solids.add(Towers::blockBetween({middle, 5.2f},
                                              porchHalfWidth - carriagewayHalfWidth,
                                              10.6f,
                                              belowTheGround,
                                              8.7f,
                                              sandstone));
        addStairs(porch.solids, side);
    }

    addPorchWalls(landmark, place);
    landmark.solidGroups.add(std::move(porch));
}
} // namespace blendiny::Landmarks::NaturalHistory
