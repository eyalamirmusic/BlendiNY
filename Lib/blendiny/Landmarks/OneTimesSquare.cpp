#include "LandmarkEntries.h"
#include "SignBoards.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace OneTimesSquare
{
using namespace SignBoards;
using Shapes::ScreenPattern;
using Shapes::ScreenPicture;
using World::PointXZ;

// The sizes and places are from districts/times.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pictures are not.
constexpr auto roof = 76.32f;
constexpr auto crownRoof = 104.49f;

constexpr auto southWest = PointXZ {-9.39f, 21.16f};
constexpr auto southEast = PointXZ {9.38f, 21.24f};
constexpr auto northEast = PointXZ {-1.68f, -21.31f};
constexpr auto northWest = PointXZ {-8.31f, -21.31f};
constexpr auto innerStep = PointXZ {-8.54f, 3.47f};
constexpr auto outerStep = PointXZ {-9.39f, 3.47f};

constexpr auto flame =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0xd8, 0x10, 0x3c}, {0xff, 0x7a, 0x18}, {0xff, 0xe0, 0x6a}}}};
constexpr auto mosaic =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0x10, 0x1a, 0x5c}, {0x18, 0x9c, 0xff}, {0xff, 0x3d, 0x9a}}}};
constexpr auto ribbons =
    ScreenPicture {ScreenPattern::stripes,
                   {{{0xf4, 0xf2, 0xea}, {0xe8, 0x1c, 0x2e}, {0x22, 0x3a, 0xc8}}}};
constexpr auto dusk =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0x24, 0x0a, 0x70}, {0xd0, 0x28, 0xb0}, {0x40, 0xd8, 0xff}}}};
constexpr auto meadow =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0x06, 0x50, 0x3a}, {0x30, 0xd0, 0x70}, {0xf6, 0xf0, 0x48}}}};
constexpr auto candy =
    ScreenPicture {ScreenPattern::stripes,
                   {{{0xff, 0x4f, 0xa0}, {0xff, 0xd2, 0x3a}, {0xfb, 0xfb, 0xf4}}}};
constexpr auto gold =
    ScreenPicture {ScreenPattern::gradient,
                   {{{0xf0, 0x90, 0x10}, {0xff, 0xd8, 0x50}, {0xff, 0xf8, 0xd8}}}};
constexpr auto headlines =
    ScreenPicture {ScreenPattern::ticker,
                   {{{0x0c, 0x0a, 0x12}, {0xff, 0xa0, 0x20}, {0xff, 0xf0, 0xd8}}}};
constexpr auto news =
    ScreenPicture {ScreenPattern::ticker,
                   {{{0x10, 0x12, 0x3c}, {0x60, 0xe0, 0xff}, {0xff, 0xff, 0xff}}}};

eacp::Vector<Tier> walls()
{
    auto stack =
        Towers::Stack {.look = Towers::glassWalls(4), .storeys = {4.02f, 8.04f}};
    stack.add({southWest, southEast, northEast, northWest, innerStep, outerStep},
              0.f,
              roof);
    stack.add(
        {{-8.22f, -1.7f}, {3.27f, -1.7f}, {-1.55f, -20.72f}, {-8.22f, -20.72f}},
        roof,
        crownRoof);

    return std::move(stack.tiers);
}

// Wider than the narrow end of the building that carries it.
SolidGroup northStack()
{
    constexpr auto width = 16.41f;
    constexpr auto front = 2.133f;
    constexpr auto depth = 0.8f;

    auto group = SolidGroup {{{{-5.01f, -21.31f}, eacp::Maths::pi}}, {}};
    auto& solids = group.solids;

    solids.add(block({0.f, 53.84f, 0.721f}, {16.78f, 91.3f, 1.6f}, cabinet));

    for (auto side: {-1.f, 1.f})
        solids.add(
            block({side * 5.3f, 55.12f, -0.97f}, {4.42f, 90.51f, 3.5f}, steel));

    solids.add(sign(headlines, {0.f, 8.543f, 2.219f}, 16.5f, 0.947f, 2.4f));
    solids.add(sign(flame, {0.f, 24.53f, front}, width, 30.51f, depth));
    solids.add(sign(mosaic, {0.f, 55.28f, front}, width, 30.54f, depth));
    solids.add(sign(ribbons, {0.f, 82.26f, front}, width, 22.62f, depth));
    solids.add(sign(gold, {0.f, 96.53f, front}, width, 5.14f, depth));
    solids.add(sign(dusk, {0.f, 101.64f, 1.38f}, 13.72f, 4.14f, 2.2f));
    solids.add(sign(candy, {0.f, 106.73f, 0.457f}, 11.45f, 4.36f, 1.2f));

    for (auto side: {-1.f, 1.f})
        solids.add(bar({side * 3.f, crownRoof - 0.2f, -4.5f},
                       {side * 3.f, 108.4f, -0.5f},
                       0.24f,
                       steel));

    return group;
}

// Between two places on the edge, in metres from its start. Where the wall goes on
// round a corner, the two cases meet before their pictures.
SolidGroup headlinesOn(const Edge& edge, float start, float end)
{
    constexpr auto height = 8.57f;
    constexpr auto reach = 0.648f;

    auto middle = (start + end - edge.length()) * 0.5f;

    return {{edge.frame()},
            {sign(headlines, {middle, height, reach}, end - start, 1.19f, 0.8f)}};
}

void addHeadlines(Landmark& landmark)
{
    constexpr auto south = Edge {southWest, southEast};
    constexpr auto east = Edge {southEast, northEast};
    constexpr auto westNorth = Edge {northWest, innerStep};
    constexpr auto westSouth = Edge {outerStep, southWest};

    constexpr auto pastCorner = 0.448f;
    constexpr auto liftStart = 14.7f;
    constexpr auto liftEnd = 19.8f;
    constexpr auto northStackAt = 40.8f;

    auto& groups = landmark.solidGroups;
    groups.add(headlinesOn(south, -pastCorner, south.length() + pastCorner));
    groups.add(headlinesOn(east, -pastCorner, liftStart));
    groups.add(headlinesOn(east, liftEnd, northStackAt));
    groups.add(headlinesOn(westNorth, 0.3f, westNorth.length()));
    groups.add(headlinesOn(westSouth, 0.2f, westSouth.length() + pastCorner));
}

// Two pictures that meet at the corner.
void addSouthWestCorner(Landmark& landmark)
{
    constexpr auto corner = PointXZ {-9.44f, 21.24f};
    constexpr auto middle = 25.16f;
    constexpr auto height = 31.24f;
    constexpr auto reach = 0.96f;
    constexpr auto depth = 1.2f;
    constexpr auto lengthSouth = 13.5f;
    constexpr auto lengthWest = 13.17f;

    // The case ends behind the front of the other's.
    constexpr auto pastCorner = reach - 0.03f - screenRim;

    auto southWidth = lengthSouth + pastCorner;
    auto westWidth = lengthWest + pastCorner;

    landmark.solidGroups.add({{{corner, 0.f}},
                              {sign(meadow,
                                    {southWidth * 0.5f - pastCorner, middle, reach},
                                    southWidth,
                                    height,
                                    depth)}});
    landmark.solidGroups.add({{{corner, -eacp::Maths::halfPi}},
                              {sign(meadow,
                                    {pastCorner - westWidth * 0.5f, middle, reach},
                                    westWidth,
                                    height,
                                    depth)}});
}

// Seventh Avenue.
SolidGroup eastSide()
{
    constexpr auto wall = Edge {southEast, northEast};
    constexpr auto lift = -4.72f;
    constexpr auto canopy = -4.16f;
    constexpr auto canopyFront = 3.087f;
    constexpr auto canopyLength = 30.12f;

    auto group = SolidGroup {{wall.frame()}, {}};
    auto& solids = group.solids;

    // Narrower than the original's, whose far end is behind the north stack.
    solids.add(sign(dusk, {12.6f, 32.54f, 1.219f}, 11.2f, 45.36f, 1.5f));
    solids.add(sign(ribbons, {2.31f, 12.68f, 0.909f}, 8.28f, 6.48f, 1.2f));

    solids.add(block({lift, 42.9f, 0.69f}, {4.41f, 84.47f, 1.57f}, steel));

    for (auto side: {-1.f, 1.f})
    {
        solids.add(block({lift + side * 2.29f, 42.77f, 1.23f},
                         {0.208f, 85.31f, 2.53f},
                         aluminium));
        solids.add(block({lift + side * 1.68f, 42.8f, 1.5f},
                         {0.112f, 84.86f, 0.31f},
                         {0xf2, 0xf0, 0xe8}));
    }

    for (auto height: {31.5f, 72.64f})
        solids.add(block({lift, height, 2.36f}, {4.66f, 4.24f, 1.74f}, aluminium));

    solids.add(block({canopy, 6.12f, 1.4f}, {30.13f, 0.42f, 3.f}, cabinet));
    solids.add(sign(news, {canopy, 6.49f, canopyFront}, canopyLength, 0.965f, 0.4f));

    return group;
}

SolidGroup terrace()
{
    constexpr auto deck = roof + 0.21f;
    constexpr auto pale = Shapes::SrgbColour {0xad, 0xb1, 0xae};
    const auto outline = World::Ring {
        {-9.68f, 22.05f}, {10.21f, 22.05f}, {4.28f, -0.69f}, {-9.68f, -0.69f}};
    const auto well = World::Ring {
        {-5.64f, 18.17f}, {3.92f, 18.17f}, {-0.21f, 3.72f}, {-5.64f, 3.72f}};

    return {
        {Frame {{0.f, 0.f}, 0.f}},
        {{.shape = Frustum {deck - 0.73f, deck, outline, outline}, .colour = pale},
         {.shape = Frustum {deck, deck + 1.22f, well, well}, .colour = aluminium}}};
}

void addRails(Landmark& landmark, const World::Ring& outline, float foot)
{
    constexpr auto spacing = 2.2f;
    constexpr auto height = 1.2f;

    auto add = [&](const eacp::Maths::Vec3& from, const eacp::Maths::Vec3& to)
    {
        landmark.thinBars.add({.from = from,
                               .to = to,
                               .thickness = 0.07f,
                               .farThickness = 0.f,
                               .colour = aluminium,
                               .isRound = false});
    };

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];
        auto numPosts = (int) std::ceil(Edge {from, to}.length() / spacing);

        for (auto rail: {0.6f, height})
            add({from.x, foot + rail, from.z}, {to.x, foot + rail, to.z});

        for (auto post = 0; post < numPosts; ++post)
        {
            auto share = (float) post / (float) numPosts;
            auto x = std::lerp(from.x, to.x, share);
            auto z = std::lerp(from.z, to.z, share);
            add({x, foot, z}, {x, foot + height, z});
        }
    }
}

Lathe ballAt(float middle)
{
    constexpr auto radius = 1.905f;
    constexpr auto numBands = 12;

    auto ball = Lathe {{}, 24};

    for (auto ring = 0; ring <= numBands; ++ring)
    {
        auto turn = std::numbers::pi_v<float> * (float) ring / (float) numBands;
        auto isEnd = ring == 0 || ring == numBands;
        ball.profile.add({middle - radius * std::cos(turn),
                          isEnd ? 0.f : radius * std::sin(turn)});
    }

    return ball;
}

SolidGroup mastAndBall()
{
    constexpr auto top = crownRoof + 42.367f;
    constexpr auto ballMiddle = top - 4.34f;

    auto pole = [](float bottom, float end, float radius)
    { return Lathe {{{bottom, radius}, {end, radius}}, 12}; };

    return {{Frame {{-4.54f, -13.12f}, 0.f}},
            {{.shape = pole(crownRoof - 0.1f, crownRoof + 1.24f, 2.56f),
              .colour = steel},
             {.shape = pole(crownRoof + 1.24f, crownRoof + 2.f, 1.46f),
              .colour = aluminium},
             {.shape = pole(crownRoof, top, 0.273f), .colour = aluminium},
             {.shape = pole(top, top + 0.33f, 0.176f), .colour = {0xc7, 0x1f, 0x24}},
             {.shape = ballAt(ballMiddle),
              .colour = {0xe6, 0xf0, 0xff},
              .isMetal = true}}};
}
} // namespace OneTimesSquare

Landmark oneTimesSquare()
{
    using namespace OneTimesSquare;

    auto landmark = Landmark {};
    landmark.name = "One Times Square";
    landmark.bins = {1022581};
    landmark.frame = {{-951.815f, -3817.867f}, Towers::gridTurn};
    landmark.tiers = walls();

    landmark.solidGroups.add(northStack());

    addHeadlines(landmark);
    addSouthWestCorner(landmark);
    landmark.solidGroups.add(eastSide());
    landmark.solidGroups.add(terrace());
    landmark.solidGroups.add(mastAndBall());

    addRails(landmark,
             {{-9.6f, 21.97f}, {10.1f, 21.97f}, {4.2f, -0.6f}, {-9.6f, -0.6f}},
             roof + 0.21f);
    return landmark;
}
} // namespace blendiny::Landmarks
