#include "Metropolitan.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>
#include <utility>

namespace blendiny::Landmarks::Metropolitan
{
namespace
{
// The plan, heights and colours are from districts/met.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto pavilionFront = 84.35f;
constexpr auto wallBehindArches = 83.53f;
constexpr auto archSpacing = 17.8f;
constexpr auto archFoot = 3.5f;

// Up one side of an arch, round its head and down the other.
Solid mouldingAround(float radius,
                     float width,
                     float proud,
                     Shapes::SrgbColour colour)
{
    constexpr auto numSteps = 20;
    constexpr auto springing = 13.87f;
    constexpr auto inTheWall = -0.1f;

    auto sweep = Sweep {.section = {{0.f, inTheWall, {}},
                                    {0.f, proud, {}},
                                    {width, proud, {}},
                                    {width, inTheWall, {}}}};

    auto addStation = [&](float degrees, float height)
    {
        auto turn = eacp::Maths::radians(degrees);
        auto away = eacp::Maths::Vec3 {std::cos(turn), std::sin(turn), 0.f};
        auto middle = eacp::Maths::Vec3 {0.f, height, pavilionFront};
        sweep.path.add({middle + away * radius, away, {0.f, 0.f, 1.f}});
    };

    addStation(180.f, archFoot);

    for (auto step = 0; step <= numSteps; ++step)
        addStation(180.f - 180.f * (float) step / (float) numSteps, springing);

    addStation(0.f, archFoot);

    return {.shape = std::move(sweep), .colour = colour};
}

void addArchOpening(eacp::Vector<Solid>& solids)
{
    constexpr auto splay = Shapes::SrgbColour {0x5e, 0x52, 0x47};

    auto opening = Panel {.foot = archFoot,
                          .width = 9.12f,
                          .height = 14.93f,
                          .wall = wallBehindArches,
                          .steps = 20};
    auto wall = Archway {.left = -archSpacing * 0.5f,
                         .right = archSpacing * 0.5f,
                         .foot = archFoot,
                         .top = 21.7f,
                         .back = wallBehindArches - 0.1f,
                         .front = pavilionFront};
    auto outline = archedPanel(opening).outline;

    for (auto corner = outline.size() - 1; corner > 1; --corner)
        wall.curve.add(outline[corner]);

    solids.add({.shape = std::move(wall), .colour = stone});

    opening.width += 0.1f;
    opening.height += 0.05f;
    solids.add({.shape = archedPanel(opening), .colour = splay});
    solids.add({.shape = archedPanel(
                    {0.f, 12.59f, 7.84f, 4.61f, wallBehindArches, 0.14f, {}, 20}),
                .colour = glass});
    solids.add(mouldingAround(4.52f, 0.28f, 0.29f, pale));
    solids.add(mouldingAround(4.81f, 0.63f, 0.19f, stone));
    solids.add(mouldingAround(5.76f, 0.34f, 0.36f, pale));

    addBlocks(solids,
              {{{0.f, 20.09f, 84.97f}, {1.09f, 1.18f, 0.82f}, pale},
               {{-1.43f, 15.04f, 83.95f}, {0.49f, 4.98f, 0.69f}, stone},
               {{1.43f, 15.04f, 83.95f}, {0.49f, 4.98f, 0.69f}, stone},
               {{0.f, 8.67f, 84.04f}, {9.85f, 0.28f, 1.26f}, trim},
               {{0.f, 9.02f, 84.06f}, {9.88f, 0.48f, 1.26f}, pale},
               {{0.f, 10.68f, 83.87f}, {9.25f, 2.91f, 0.86f}, pale},
               {{0.f, 10.86f, 84.38f}, {8.5f, 1.8f, 0.1f}, cream},
               {{0.f, 12.12f, 84.04f}, {9.85f, 0.19f, 1.26f}, aged},
               {{0.f, 12.31f, 84.04f}, {9.85f, 0.16f, 1.26f}, pale},
               {{0.f, 12.54f, 83.92f}, {9.16f, 0.26f, 1.1f}, pale}});
}

// Doors or blind windows between four piers, below an arch.
void addLowerBays(eacp::Vector<Solid>& solids, float spacing, bool hasDoors)
{
    for (auto pier: {-1.5f, -0.5f, 0.5f, 1.5f})
    {
        auto x = pier * spacing;
        addBlocks(solids,
                  {{{x, 6.08f, 84.08f}, {0.56f, 5.13f, 1.08f}, stone},
                   {{x, 8.35f, 84.11f}, {0.77f, 0.3f, 1.18f}, cream},
                   {{x, 4.f, 84.11f}, {0.73f, 0.87f, 1.16f}, trim}});
    }

    for (auto x: {-spacing, 0.f, spacing})
        if (hasDoors)
            addBlocks(solids,
                      {{{x, 6.08f, 83.74f}, {spacing, 5.13f, 0.53f}, dark},
                       {{x, 6.04f, 83.9f}, {1.93f, 4.77f, 0.3f}, glass},
                       {{x, 6.04f, 84.f}, {0.09f, 4.77f, 0.3f}, bronze},
                       {{x, 6.42f, 84.f}, {1.93f, 0.11f, 0.3f}, bronze}});
        else
            addBlocks(solids,
                      {{{x, 6.08f, 83.74f}, {spacing, 5.13f, 0.53f}, stone},
                       {{x, 6.67f, 84.1f}, {1.43f, 2.04f, 0.48f}, trim},
                       {{x, 6.68f, 84.2f}, {1.01f, 1.73f, 0.31f}, dark}});
}

// Above a pair of columns, left in the rough for sculptures that were never carved.
void addUncarvedBlocks(eacp::Vector<Solid>& solids)
{
    for (auto row = 0; row < 3; ++row)
    {
        auto width = 1.452f - 0.09f * (float) row;
        auto numBlocks = 5 - row;

        for (auto index = 0; index < numBlocks; ++index)
        {
            auto x = width * ((float) index - (float) (numBlocks - 1) * 0.5f);
            auto depth = 1.95f + 0.045f * (float) ((index * 3 + row * 2) % 5);
            addBlocks(solids,
                      {{{x, 25.42f + 0.707f * (float) row, 86.92f},
                        {width - 0.06f, 0.71f, depth},
                        (index + 2 * row) % 3 == 0 ? aged : cream}});
        }
    }

    addBlocks(solids,
              {{{0.f, 24.956f, 86.74f}, {8.02f, 0.34f, 2.334f}, trim},
               {{-0.1f, 27.53f, 86.9f}, {1.92f, 0.79f, 1.69f}, trim},
               {{0.03f, 28.13f, 87.f}, {0.91f, 0.5f, 1.22f}, aged}});
}

void addColumnPairs(Landmark& landmark)
{
    auto pairs = SolidGroup {};
    auto columns = SolidGroup {};

    for (auto pair: {-1.5f, -0.5f, 0.5f, 1.5f})
    {
        auto x = pair * archSpacing;
        pairs.places.add({{x, 0.f}});
        columns.places.add({{{x - 2.64f, 86.17f}}, {{x + 2.64f, 86.17f}}});
    }

    pairs.solids.add(Towers::blockBetween(
        {0.f, 86.2f}, 8.44f, 4.53f, belowThePlaza, 3.86f, stone));
    addBlocks(pairs.solids,
              {{{0.f, 3.77f, 86.33f}, {8.64f, 0.32f, 4.56f}, pale},
               {{0.f, 21.36f, 86.22f}, {8.75f, 1.51f, 3.74f}, cream},
               {{0.f, 22.33f, 86.22f}, {9.32f, 0.58f, 4.55f}, trim},
               {{0.f, 22.75f, 86.14f}, {9.6f, 0.43f, 5.15f}, pale},
               {{0.f, 23.63f, 86.13f}, {8.5f, 1.36f, 3.35f}, stone},
               {{0.f, 24.56f, 86.01f}, {8.82f, 0.51f, 3.82f}, cream}});
    addUncarvedBlocks(pairs.solids);

    addBlocks(columns.solids,
              {{{0.f, 4.31f, 0.f}, {3.03f, 1.26f, 3.03f}, stone},
               {{0.f, 4.91f, 0.f}, {3.1f, 0.21f, 3.1f}, pale},
               {{0.f, 20.47f, 0.f}, {3.1f, 0.4f, 3.1f}, pale}});
    columns.solids.add({.shape = Lathe {.profile = {{5.f, 1.41f},
                                                    {5.46f, 1.37f},
                                                    {5.75f, 1.11f},
                                                    {12.3f, 1.063f},
                                                    {18.42f, 0.956f},
                                                    {18.53f, 1.03f},
                                                    {19.34f, 1.15f},
                                                    {20.33f, 1.46f}},
                                        .sides = 20},
                        .colour = cream});

    landmark.solidGroups.add(std::move(pairs));
    landmark.solidGroups.add(std::move(columns));
}
} // namespace

void addPavilion(Landmark& landmark)
{
    constexpr auto width = 64.14f;
    constexpr auto middle = World::PointXZ {0.f, 65.07f};
    constexpr auto depth = 2.f * (wallBehindArches - middle.z);
    constexpr auto footDepth = 2.f * (pavilionFront - middle.z);

    auto& solids = landmark.solids;
    solids.add(
        Towers::blockBetween(middle, width, depth, belowThePlaza, 22.78f, stone));
    solids.add(Towers::blockBetween(
        middle, width, footDepth, belowThePlaza, archFoot, stone));
    landmark.streetWalls.add(Towers::centredBlock(middle, width, footDepth));

    addBlocks(solids,
              {{{-29.385f, 12.6f, 83.89f}, {5.37f, 18.2f, 0.92f}, stone},
               {{29.385f, 12.6f, 83.89f}, {5.37f, 18.2f, 0.92f}, stone},
               {{0.f, 24.02f, 65.04f}, {64.35f, 4.69f, 39.22f}, stone},
               {{0.f, 26.45f, 65.14f}, {65.08f, 0.39f, 40.13f}, pale},
               {{0.f, 26.73f, 65.14f}, {61.f, 0.2f, 35.1f}, lead},
               {{0.f, 20.92f, 84.52f}, {64.46f, 0.42f, 0.61f}, trim},
               {{0.f, 21.45f, 84.65f}, {64.46f, 0.66f, 0.87f}, cream},
               {{0.f, 22.17f, 84.88f}, {64.46f, 0.33f, 1.33f}, pale},
               {{0.f, 22.44f, 84.99f}, {64.46f, 0.23f, 1.55f}, trim},
               {{0.f, 22.68f, 85.14f}, {64.46f, 0.31f, 1.85f}, pale},
               {{0.f, 26.17f, 84.84f}, {64.46f, 0.33f, 1.24f}, pale}});

    auto arches =
        SolidGroup {.places = {{{-archSpacing, 0.f}}, {}, {{archSpacing, 0.f}}}};
    auto sideArches =
        SolidGroup {.places = {{{-archSpacing, 0.f}}, {{archSpacing, 0.f}}}};
    addArchOpening(arches.solids);
    addLowerBays(sideArches.solids, 2.93f, false);
    addLowerBays(solids, 2.23f, true);
    landmark.solidGroups.add(std::move(arches));
    landmark.solidGroups.add(std::move(sideArches));

    addColumnPairs(landmark);
}
} // namespace blendiny::Landmarks::Metropolitan
