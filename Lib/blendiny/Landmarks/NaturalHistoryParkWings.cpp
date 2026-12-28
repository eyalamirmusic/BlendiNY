#include "Metropolitan.h"
#include "NaturalHistory.h"

#include <eacp/Core/Maths/Constants.h>

#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto wingFront = 95.37f;
constexpr auto metal = Shapes::SrgbColour {0x45, 0x48, 0x47};

struct WingSpan
{
    float middle() const { return (downtown + uptown) * 0.5f; }
    float width() const { return uptown - downtown; }

    float downtown = 0.f;
    float uptown = 0.f;
    float top = 0.f;
};

// The arched one of the main floor.
void addTallWindow(eacp::Vector<Solid>& solids, float x, float width)
{
    constexpr auto foot = 10.987f;
    constexpr auto straightHeight = 7.804f;
    constexpr auto springing = foot + straightHeight;

    auto pane = Panel {.across = x,
                       .foot = foot,
                       .width = width,
                       .height = straightHeight + width * 0.5f,
                       .wall = wingFront,
                       .proud = 0.16f,
                       .rise = {},
                       .steps = 8};
    auto frame = pane;
    frame.width += 0.6f;
    frame.height += 0.3f;
    frame.proud = 0.12f;

    solids.add({.shape = archedPanel(frame), .colour = stone});
    solids.add({.shape = archedPanel(pane), .colour = glass});

    Metropolitan::addBlocks(
        solids,
        {{{x, springing, wingFront}, {width, 0.167f, 0.5f}, metal},
         {{x, foot + straightHeight * 0.5f, wingFront},
          {0.12f, straightHeight, 0.4f},
          metal},
         {{x, foot - 0.15f, wingFront + 0.2f},
          {width + 0.474f, 0.219f, 0.724f},
          granite}});
}

void addWingFront(eacp::Vector<Solid>& solids, const WingSpan& wing)
{
    constexpr auto numBays = 11;

    struct Course
    {
        float middle = 0.f;
        float height = 0.f;
        float depth = 0.f;
        Shapes::SrgbColour colour {};
    };

    auto pitch = wing.width() / (float) numBays;

    for (auto [middle, height, depth, colour]:
         {Course {4.989f, 0.512f, 0.806f, granite},
          Course {9.621f, 0.187f, 0.797f, stone},
          Course {10.244f, 0.527f, 0.942f, paleStone},
          Course {21.819f, 0.224f, 0.823f, shadedStone},
          Course {22.117f, 0.454f, 1.32f, granite},
          Course {wing.top - 0.986f, 0.488f, 0.966f, stone},
          Course {wing.top - 0.432f, 0.523f, 1.826f, granite},
          Course {wing.top + 0.051f, 0.216f, 1.954f, paleStone},
          Course {wing.top + 0.592f, 0.924f, 0.4f, granite},
          Course {wing.top + 1.089f, 0.178f, 0.6f, stone}})
        Metropolitan::addBlocks(solids,
                                {{{wing.middle(), middle, wingFront},
                                  {wing.width() + 0.3f, height, depth},
                                  colour}});

    for (auto bay = 0; bay < numBays; ++bay)
    {
        auto isOuter = bay == 0 || bay == numBays - 1;
        auto x = wing.downtown + pitch * ((float) bay + 0.5f);

        addPlainWindow(solids, {x, 7.392f, wingFront}, 2.288f, 3.37f);
        addTallWindow(solids, x, isOuter ? 2.541f : 2.972f);
        addPlainWindow(solids, {x, 24.696f, wingFront}, 2.067f, 3.245f);

        if (bay == numBays - 1)
            continue;

        auto pier = x + pitch * 0.5f;
        Metropolitan::addBlocks(
            solids,
            {{{pier, 15.995f, wingFront}, {0.541f, 10.762f, 0.795f}, granite},
             {{pier, 21.2f, wingFront}, {0.85f, 0.75f, 1.2f}, paleStone}});
    }
}

// Of the gallery between the Rose Center and Central Park West, on 81st Street.
void addCourtWindows(Landmark& landmark)
{
    auto group = SolidGroup {};
    group.places.add({{92.111f, 50.051f}, eacp::Maths::radians(90.f)});

    for (auto column = -3; column <= 3; ++column)
        for (auto row = 0; row < 3; ++row)
            addPlainWindow(
                group.solids,
                {4.873f * (float) column, 6.61f + 5.66f * (float) row, 0.f},
                2.531f,
                3.94f);

    landmark.solidGroups.add(std::move(group));
}
} // namespace

void addParkWings(Landmark& landmark)
{
    constexpr auto depth = 30.58f;
    constexpr auto wingSlate = Shapes::SrgbColour {0x59, 0x67, 0x6c};
    constexpr auto plant = Shapes::SrgbColour {0x91, 0x8b, 0x7e};

    for (auto& wing:
         {WingSpan {-55.14f, -8.31f, 29.014f}, WingSpan {48.35f, 95.972f, 28.136f}})
    {
        auto x = wing.middle();
        auto width = wing.width();

        addWalls(landmark,
                 {{x, wingFront - depth * 0.5f}, width, depth},
                 wing.top,
                 granite);
        addRoof(landmark,
                {.plan = {{x, 79.919f}, width + 0.157f, 29.471f},
                 .foot = wing.top - 0.034f,
                 .rise = 1.917f,
                 .topShare = 0.858f,
                 .colour = wingSlate});
        Metropolitan::addBlocks(landmark.solids,
                                {{{x, wing.top + 1.904f, 71.318f},
                                  {width * 0.76f, 3.441f, 9.812f},
                                  plant},
                                 {{x, wing.top + 3.649f, 71.318f},
                                  {width * 0.764f, 0.242f, 9.893f},
                                  {0x69, 0x75, 0x7a}}});
        addWingFront(landmark.solids, wing);
    }

    addWalls(landmark, {{90.f, 82.177f}, 12.f, 26.4f}, 26.957f, granite);
    addWalls(landmark, {{96.f, 86.55f}, 10.79f, 5.816f}, 25.71f, granite);
    addWalls(landmark, {{73.126f, 50.051f}, 37.97f, 37.09f}, 22.107f, granite);
    addCourtWindows(landmark);
}
} // namespace blendiny::Landmarks::NaturalHistory
