#include "Metropolitan.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <utility>

namespace blendiny::Landmarks::Metropolitan
{
namespace
{
// The plan, heights and colours are from districts/met.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.

// A tall arched window in a stone frame.
void addWingBay(eacp::Vector<Solid>& solids, const Panel& window)
{
    auto frame = window;
    frame.width += 0.64f;
    frame.height += 0.32f;
    frame.proud -= 0.06f;

    auto x = window.across;
    auto wall = window.wall;
    auto top = window.foot + window.height;
    auto springing = top - window.width * 0.5f;

    solids.add({.shape = archedPanel(frame), .colour = pale});
    solids.add({.shape = archedPanel(window), .colour = glass});
    addBlocks(solids,
              {{{x, springing, wall + 0.12f}, {window.width, 0.14f, 0.3f}, dark},
               {{x, window.foot - 0.12f, wall + 0.18f},
                {window.width + 0.72f, 0.24f, 0.61f},
                pale},
               {{x, top + 0.17f, wall + 0.2f}, {0.39f, 0.57f, 0.59f}, pale}});
}

void addStandingWalls(Landmark& landmark,
                      World::PointXZ middle,
                      World::PointXZ size,
                      float top)
{
    landmark.solids.add(
        Towers::blockBetween(middle, size.x, size.z, belowThePlaza, top, stone));
    landmark.streetWalls.add(
        Towers::centredBlock(middle, size.x + 0.6f, size.z + 0.6f));
}

// Three windows under pediments, beside the pavilion.
void addInnerWing(Landmark& landmark, float side)
{
    auto& solids = landmark.solids;
    addStandingWalls(landmark, {side * 39.7f, 67.32f}, {15.38f, 31.06f}, 19.9f);
    addBlocks(solids,
              {{{39.7f, 20.1f, 67.42f}, {15.74f, 0.67f, 31.9f}, pale},
               {{39.7f, 19.32f, 83.05f}, {15.4f, 0.25f, 0.88f}, aged},
               {{39.7f, 15.47f, 83.17f}, {15.55f, 0.38f, 0.88f}, trim}},
              side);

    for (auto x: {34.65f, 39.67f, 44.69f})
    {
        addBlocks(solids,
                  {{{x, 9.26f, 82.85f}, {2.38f, 5.47f, 0.2f}, glass},
                   {{x, 10.51f, 82.85f}, {2.38f, 0.12f, 0.4f}, dark},
                   {{x - 1.33f, 9.43f, 83.13f}, {0.35f, 5.79f, 0.85f}, cream},
                   {{x + 1.33f, 9.43f, 83.13f}, {0.35f, 5.79f, 0.85f}, cream},
                   {{x, 6.46f, 83.3f}, {3.37f, 0.36f, 1.04f}, pale},
                   {{x, 12.32f, 83.3f}, {3.71f, 0.65f, 1.1f}, pale},
                   {{x, 17.61f, 82.9f}, {3.57f, 2.43f, 0.3f}, trim},
                   {{x, 17.61f, 83.f}, {3.24f, 2.11f, 0.41f}, cream}},
                  side);
        solids.add({.shape = gable({{side * x, 12.6f, 83.32f}, 3.71f, 1.16f},
                                   0.9f,
                                   Ridge::outwards),
                    .colour = pale});
    }
}

// Set back behind the entrance at street level.
void addMiddleWing(Landmark& landmark, float side)
{
    auto& solids = landmark.solids;
    addStandingWalls(landmark, {side * 68.25f, 68.03f}, {41.86f, 29.64f}, 18.1f);
    addStandingWalls(landmark, {side * 65.46f, 84.21f}, {36.1f, 2.95f}, 3.75f);
    addBlocks(solids,
              {{{68.25f, 18.37f, 67.91f}, {42.19f, 0.56f, 31.17f}, pale},
               {{68.25f, 18.02f, 83.17f}, {42.25f, 0.21f, 0.9f}, aged},
               {{68.25f, 15.12f, 83.09f}, {41.93f, 0.38f, 0.78f}, trim},
               {{60.6f, 4.48f, 83.13f}, {57.1f, 0.42f, 0.94f}, pale},
               {{65.46f, 3.84f, 84.37f}, {36.38f, 0.28f, 3.18f}, pale},
               {{67.4f, 1.8f, 85.7f}, {8.14f, 3.9f, 0.26f}, glass},
               {{65.98f, 1.8f, 85.8f}, {0.38f, 3.9f, 0.3f}, bronze},
               {{68.82f, 1.8f, 85.8f}, {0.38f, 3.9f, 0.3f}, bronze},
               {{67.4f, 4.04f, 86.82f}, {10.f, 0.25f, 2.77f}, dark},
               {{67.4f, 4.22f, 88.23f}, {10.f, 0.28f, 0.19f}, bronze}},
              side);

    for (auto bay = 0; bay < 8; ++bay)
    {
        auto x = 49.96f + 5.22f * (float) bay;
        addWingBay(solids, {side * x, 6.11f, 3.04f, 7.72f, 82.85f, 0.2f, {}, 10});
        addBlocks(solids,
                  {{{x + 2.5f, 9.84f, 82.94f}, {0.81f, 10.45f, 0.54f}, pale}},
                  side);
    }
}

void addEndWing(Landmark& landmark, float side)
{
    auto& solids = landmark.solids;
    addStandingWalls(landmark, {side * 120.68f, 72.72f}, {62.98f, 43.12f}, 18.5f);
    addBlocks(solids,
              {{{120.68f, 18.63f, 72.75f}, {64.f, 0.52f, 44.71f}, pale},
               {{120.68f, 19.21f, 72.73f}, {61.99f, 0.74f, 42.37f}, trim},
               {{120.68f, 19.63f, 72.79f}, {60.f, 0.22f, 41.05f}, lead},
               {{120.68f, 14.92f, 94.4f}, {63.01f, 0.51f, 0.69f}, pale},
               {{120.68f, 4.26f, 94.46f}, {63.08f, 0.42f, 0.87f}, cream}},
              side);

    for (auto bay = 0; bay < 11; ++bay)
    {
        auto x = 93.72f + 5.39f * (float) bay;
        addWingBay(solids, {side * x, 5.98f, 3.06f, 7.21f, 94.28f, 0.2f, {}, 10});
        addBlocks(solids,
                  {{{x + 2.65f, 9.72f, 94.44f}, {0.9f, 10.21f, 0.61f}, cream},
                   {{x + 2.65f, 14.6f, 94.53f}, {1.27f, 0.5f, 0.83f}, pale},
                   {{x, 2.72f, 94.28f}, {1.95f, 1.84f, 0.2f}, glass}},
                  side);
    }

    auto flank = SolidGroup {};
    flank.places.add({{side * 152.17f, 72.75f}, eacp::Maths::radians(side * 90.f)});
    addBlocks(flank.solids, {{{0.f, 14.92f, 0.12f}, {43.1f, 0.51f, 0.69f}, pale}});

    for (auto bay = -3; bay <= 3; ++bay)
        addWingBay(flank.solids,
                   {5.64f * (float) bay, 5.8f, 2.66f, 7.26f, 0.f, 0.2f, {}, 10});

    landmark.solidGroups.add(std::move(flank));
}
} // namespace

void addWings(Landmark& landmark, float side)
{
    addInnerWing(landmark, side);
    addMiddleWing(landmark, side);
    addEndWing(landmark, side);
}
} // namespace blendiny::Landmarks::Metropolitan
