#include "LandmarkEntries.h"
#include "SignBoards.h"
#include "TierStack.h"

#include <array>

namespace blendiny::Landmarks
{
namespace TwoTimesSquare
{
using namespace SignBoards;
using Shapes::ScreenPattern;
using Shapes::ScreenPicture;
using World::PointXZ;

// The sizes and places are from districts/duffy.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pictures are not.
constexpr auto scarlet =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0xb0, 0x08, 0x18}, {0xf0, 0x1c, 0x2c}, {0xff, 0xf0, 0xe6}}}};
constexpr auto ocean =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0x06, 0x2a, 0xa0}, {0x18, 0xa8, 0xf0}, {0xe8, 0xfb, 0xff}}}};
constexpr auto carnival =
    ScreenPicture {ScreenPattern::stripes,
                   {{{0xff, 0xc8, 0x18}, {0xf0, 0x28, 0x88}, {0x38, 0x20, 0x98}}}};
constexpr auto orchid =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0xff, 0x30, 0x70}, {0xb0, 0x40, 0xf0}, {0x30, 0x40, 0xe0}}}};
constexpr auto citrus =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0x10, 0xa0, 0x50}, {0xc8, 0xe8, 0x20}, {0xff, 0xf8, 0x90}}}};
constexpr auto confetti =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0x14, 0x10, 0x30}, {0xff, 0x90, 0x18}, {0x30, 0xe0, 0xe0}}}};
constexpr auto lowerBand =
    ScreenPicture {ScreenPattern::stripes,
                   {{{0x18, 0x50, 0xe8}, {0xf8, 0xf8, 0xff}, {0x20, 0xc8, 0xf0}}}};
constexpr auto upperBand =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0x40, 0x08, 0x50}, {0xff, 0x40, 0xa8}, {0xff, 0xd8, 0x40}}}};

// The narrow end towards the square, at the middle of the wall on the street.
constexpr auto front = Frame {{6.42f, 30.345f}, -0.0026f};

Edge inFront(PointXZ from, PointXZ to)
{
    return {front.toWorld(from), front.toWorld(to)};
}

// Three pictures over each other, on a steel shaft that stands on the lower roof.
SolidGroup shaft()
{
    // The narrower half behind leaves the wings free, and reaches into the tower.
    return {{front},
            {block({0.f, 47.83f, -8.26f}, {13.446f, 58.69f, 3.362f}, cabinet),
             block({0.f, 47.3f, -11.4f}, {11.4f, 59.8f, 3.6f}, steel),
             sign(scarlet, {0.f, 29.482f, -5.591f}, 12.6f, 20.4f, 1.4f),
             sign(ocean, {0.f, 49.712f, -5.791f}, 13.261f, 18.643f, 1.2f),
             sign(carnival, {0.f, 69.785f, -5.253f}, 17.09f, 19.99f, 1.7f)}};
}

// A tall picture turned towards the steps, over a smaller one.
SolidGroup wing(PointXZ middle,
                float turn,
                const ScreenPicture& tall,
                const ScreenPicture& small)
{
    return {{{front.toWorld(middle), front.turn + turn}},
            {sign(tall, {0.f, 41.378f, 0.176f}, 10.503f, 29.326f, 1.1f),
             sign(small, {0.f, 20.73f, 0.176f}, 10.204f, 11.054f, 1.1f)}};
}

// From the building to the back of both wings.
SolidGroup wingArms()
{
    constexpr auto numArms = 5;
    constexpr auto thickness = 0.32f;
    auto group = SolidGroup {{front}, {}};

    for (auto arm = 0; arm < numArms; ++arm)
    {
        auto height = 16.804f + 8.971f * (float) arm;

        group.solids.add(bar(
            {4.373f, height, -21.043f}, {12.2f, height, -18.95f}, thickness, steel));
        group.solids.add(bar({-4.373f, height, -21.043f},
                             {-15.1f, height, -18.95f},
                             thickness,
                             steel));
        group.solids.add(
            bar({-5.5f, height, -14.2f}, {-9.9f, height, -12.5f}, thickness, steel));
    }

    return group;
}

// Two bright bands round the first floors.
void addBands(Landmark& landmark)
{
    constexpr auto depth = 1.75f;
    constexpr auto gapAtCorner = 0.4f;
    constexpr auto edges = std::array {Edge {{-9.735f, -9.912f}, {-6.189f, 1.139f}},
                                       Edge {{-6.189f, 1.139f}, {6.201f, 1.139f}},
                                       Edge {{6.201f, 1.139f}, {6.749f, -10.611f}}};

    for (auto& [from, to]: edges)
    {
        auto edge = inFront(from, to);
        auto width = edge.length() - gapAtCorner;

        landmark.solidGroups.add(
            {{edge.frame()},
             {sign(lowerBand, {0.f, 7.59f, 0.084f}, width, 5.23f, depth),
              sign(upperBand, {0.f, 15.756f, 0.081f}, width, 5.273f, depth),
              block({0.f, 11.592f, -0.9f}, {width, 3.3f, 1.4f}, steel)}});
    }
}

// Along Broadway, on brackets.
void addBroadwaySide(Landmark& landmark)
{
    constexpr auto height = 14.179f;
    constexpr auto pictureHeight = 10.972f;
    constexpr auto bracketLength = 3.8f;
    constexpr auto gapAtCorner = 0.4f;

    for (auto& edge: {inFront({-15.17f, -51.668f}, {-15.479f, -35.847f}),
                      inFront({-15.479f, -35.847f}, {-12.36f, -22.f})})
    {
        auto width = edge.length() - gapAtCorner;
        auto side = SolidGroup {
            {edge.frame()},
            {sign(orchid, {0.f, height, 0.f}, width, pictureHeight, 0.6f)}};

        for (auto across: {-0.38f, 0.f, 0.38f})
            for (auto above: {-3.2f, 2.4f})
                side.solids.add(block(
                    {across * width, height + above, -0.4f - bracketLength * 0.5f},
                    {0.24f, 0.4f, bracketLength},
                    steel));

        landmark.solidGroups.add(std::move(side));
    }
}
} // namespace TwoTimesSquare

Landmark twoTimesSquare()
{
    using namespace TwoTimesSquare;

    constexpr auto wingTurn = 0.899f;

    auto landmark = Landmark {};
    landmark.name = "Two Times Square";
    landmark.bins = {1024757};
    landmark.keepsBuilding = true;
    landmark.frame = {{-1030.105f, -4220.969f}, Towers::gridTurn};

    landmark.solidGroups.add(shaft());
    landmark.solidGroups.add(wing({9.591f, -15.181f}, wingTurn, orchid, confetti));
    landmark.solidGroups.add(
        wing({-12.494f, -15.181f}, -wingTurn, citrus, carnival));
    landmark.solidGroups.add(wingArms());
    addBands(landmark);
    addBroadwaySide(landmark);
    return landmark;
}
} // namespace blendiny::Landmarks
