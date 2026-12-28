#include "LandmarkEntries.h"
#include "SignBoards.h"
#include "TierStack.h"

#include <algorithm>
#include <array>

namespace blendiny::Landmarks
{
namespace TicketBooth
{
using namespace SignBoards;
using eacp::Maths::Vec3;
using Shapes::ScreenPattern;
using Shapes::ScreenPicture;
using Shapes::SrgbColour;
using World::PointXZ;

// The sizes and colours are from districts/duffy.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pictures are not.
constexpr auto redGlass = SrgbColour {0xe1, 0x19, 0x25};
constexpr auto white = SrgbColour {0xe8, 0xe4, 0xd6};
constexpr auto silver = SrgbColour {0xc4, 0xcc, 0xcd};
constexpr auto darkGlass = SrgbColour {0x26, 0x2f, 0x36};

constexpr auto welcome =
    ScreenPicture {ScreenPattern::ticker,
                   {{{0xd8, 0x14, 0x21}, {0xff, 0xff, 0xff}, {0xff, 0xe8, 0xc0}}}};
constexpr auto poster =
    ScreenPicture {ScreenPattern::blocks,
                   {{{0xe0, 0x1d, 0x2a}, {0xff, 0xff, 0xff}, {0xff, 0x70, 0x60}}}};
constexpr auto counters =
    ScreenPicture {ScreenPattern::ticker,
                   {{{0x1c, 0x24, 0x34}, {0xff, 0xc4, 0x64}, {0x6a, 0xb8, 0xff}}}};

// Metres above the ground under the first step.
constexpr auto foundation = -0.4f;

constexpr auto numSteps = 27;
constexpr auto rise = 4.89f / (float) numSteps;
constexpr auto run = 0.59f;

// The steps climb uptown. Their right side is square to them, and their left one is
// not.
constexpr auto foot = 8.531f;
constexpr auto back = -8.619f;
constexpr auto right = 7.126f;

constexpr float leftAt(float outwards)
{
    return -3.084f + (outwards - foot) * 0.241f;
}

float heightAt(float outwards)
{
    return 0.042f
           + rise * std::clamp((foot - outwards) / run, 0.f, (float) numSteps);
}

Solid boxBetween(const Vec3& lowest, const Vec3& highest, SrgbColour colour)
{
    return block((lowest + highest) * 0.5f, highest - lowest, colour);
}

void addSteps(Landmark& landmark)
{
    constexpr auto lip = 0.12f;
    constexpr auto deepRed = SrgbColour {0x9c, 0x10, 0x1a};

    for (auto step = 0; step < numSteps; ++step)
    {
        auto front = foot - run * (float) step;
        auto top = 0.042f + rise * (float) (step + 1);
        auto left = leftAt(front);

        landmark.solids.add(boxBetween(
            {left, foundation, front - run}, {right, top - lip, front}, deepRed));
        landmark.solids.add(boxBetween(
            {left, top - lip, front - run}, {right, top, front + 0.03f}, redGlass));
    }
}

// The windows look uptown, under a red canopy.
void addWindows(Landmark& landmark)
{
    constexpr auto numWindows = 12;
    constexpr auto lastStep = foot - run * (float) numSteps;
    constexpr auto wall = back + 0.55f;
    constexpr auto roof = 4.932f;
    constexpr auto left = leftAt(lastStep);

    auto& solids = landmark.solids;
    solids.add(boxBetween({left, foundation, wall}, {right, 4.7f, lastStep}, white));
    solids.add(boxBetween({left - 0.1f, 4.7f, back - 0.55f},
                          {right + 0.1f, roof, lastStep},
                          redGlass));

    constexpr auto spacing = (right - left) / (float) numWindows;

    for (auto window = 0; window < numWindows; ++window)
    {
        auto middle = left + spacing * ((float) window + 0.5f);
        solids.add(
            block({middle, 2.3f, wall}, {spacing - 0.24f, 1.9f, 0.08f}, darkGlass));
        solids.add(block(
            {middle, 1.06f, wall - 0.1f}, {spacing - 0.1f, 0.1f, 0.36f}, silver));
    }

    auto uptown = Frame {{(left + right) * 0.5f, wall}, eacp::Maths::radians(180.f)};
    landmark.solidGroups.add(
        {{uptown},
         {sign(welcome, {0.f, 4.02f, 0.2f}, right - left - 0.5f, 0.9f, 0.4f)}});
}

// The white shell of the booth and its picture, in the side of the steps.
void addSide(Landmark& landmark, const Edge& edge)
{
    auto length = edge.length();
    auto uptown = edge.from.z < edge.to.z ? -1.f : 1.f;

    landmark.solidGroups.add(
        {{edge.frame()},
         {block({0.f, 0.72f, 0.f}, {length, 1.464f, 0.12f}, white),
          block(
              {uptown * 2.123f, 1.92f, 0.f}, {length - 4.267f, 1.25f, 0.12f}, white),
          sign(poster, {uptown * 2.6f, 1.45f, 0.14f}, 5.4f, 1.9f, 0.3f)}});
}

void addRail(Landmark& landmark, bool isOnTheRight)
{
    constexpr auto numPosts = 13;
    constexpr auto height = 1.28f;

    auto pointAt = [&](int post, float above)
    {
        auto outwards = foot - (foot - back) * (float) post / (float) numPosts;
        auto across = isOnTheRight ? right - 0.05f : leftAt(outwards) + 0.05f;
        return Vec3 {across, heightAt(outwards) + above, outwards};
    };

    auto add = [&](const Vec3& from, const Vec3& to, float thickness)
    {
        landmark.thinBars.add({.from = from,
                               .to = to,
                               .thickness = thickness,
                               .farThickness = {},
                               .colour = silver,
                               .isRound = true});
    };

    for (auto post = 0; post <= numPosts; ++post)
    {
        add(pointAt(post, -0.2f), pointAt(post, height), 0.05f);

        if (post < numPosts)
            for (auto above: {0.89f, height})
                add(pointAt(post, above), pointAt(post + 1, above), 0.05f);
    }
}

// The refreshment stand beside the steps.
constexpr auto kiosk = Frame {{-12.864f, 19.41f}, 0.235f};
constexpr auto kioskHalfWidth = 3.885f;
constexpr auto kioskHalfDepth = 3.575f;

void addKiosk(Landmark& landmark)
{
    constexpr auto canopyFoot = 2.98f;
    constexpr auto wallTop = 3.f;
    constexpr auto timber = SrgbColour {0x61, 0x3c, 0x2a};

    auto stand = SolidGroup {
        {kiosk},
        {block({0.f, 0.32f, 0.f}, {7.75f, 1.5f, 7.11f}, timber),
         block({0.f, 1.09f, 0.f}, {7.85f, 0.08f, 7.21f}, silver),
         block({0.f, 1.7f, 0.f}, {7.f, 2.6f, 6.4f}, darkGlass),
         block({0.f, 2.69f, 0.f}, {7.7f, 0.6f, 7.06f}, cabinet),
         block({0.f, canopyFoot + 0.11f, 0.f}, {8.2f, 0.22f, 7.63f}, steel),
         block({0.f, canopyFoot + 0.28f, 0.f}, {7.5f, 0.15f, 6.91f}, aluminium)}};

    for (auto across: {-1.f, 1.f})
        for (auto outwards: {-1.f, 1.f})
            stand.solids.add(block({across * 3.7f, 1.4f, outwards * 3.38f},
                                   {0.3f, 2.f * wallTop - 2.8f, 0.3f},
                                   steel));

    landmark.solidGroups.add(std::move(stand));

    for (auto side = 0; side < 4; ++side)
    {
        auto isShort = side % 2 == 1;
        auto reach = isShort ? 3.95f : 3.63f;
        auto width = isShort ? 5.4f : 6.f;
        landmark.solidGroups.add(
            {{{kiosk.centre, kiosk.turn + eacp::Maths::halfPi * (float) side}},
             {sign(counters, {0.f, 2.69f, reach}, width, 0.3f, 0.2f)}});
    }
}

World::Ring wallsOfTheKiosk()
{
    return {kiosk.toWorld({-kioskHalfWidth, kioskHalfDepth}),
            kiosk.toWorld({kioskHalfWidth, kioskHalfDepth}),
            kiosk.toWorld({kioskHalfWidth, -kioskHalfDepth}),
            kiosk.toWorld({-kioskHalfWidth, -kioskHalfDepth})};
}
} // namespace TicketBooth

Landmark ticketBooth()
{
    using namespace TicketBooth;

    auto landmark = Landmark {};
    landmark.name = "The red steps in Duffy Square";
    landmark.bins = {1085637, 1090950};
    landmark.frame = {{-1016.851f, -4163.166f}, Towers::gridTurn};

    addSteps(landmark);
    addWindows(landmark);

    constexpr auto shellFront = 2.87f;
    constexpr auto shellBack = -8.139f;
    addSide(landmark, {{right, shellFront}, {right, shellBack}});
    addSide(landmark,
            {{leftAt(shellBack), shellBack}, {leftAt(shellFront), shellFront}});

    addRail(landmark, true);
    addRail(landmark, false);
    addKiosk(landmark);

    landmark.streetWalls = {
        {{leftAt(foot), foot}, {right, foot}, {right, back}, {leftAt(back), back}},
        wallsOfTheKiosk()};

    // The city's data has grass on both sides of the walk across the square.
    landmark.paving = {
        {{-7.5f, -9.3f},
         {6.91f, -9.4f},
         {8.86f, -7.32f},
         {9.68f, -5.06f},
         {11.97f, 50.94f},
         {6.f, 51.2f}},
        {{-14.2f, -9.34f}, {-11.1f, -9.3f}, {3.1f, 51.3f}, {0.48f, 51.48f}}};
    return landmark;
}
} // namespace blendiny::Landmarks
