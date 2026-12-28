#include "PublicLibrary.h"

#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto numBays = 5;
constexpr auto bayWidth = 7.32f;
constexpr auto firstWindow = 24.14f;
constexpr auto firstColumn = 27.76f;

// A tall arched window below a smaller square one, on the wall's middle.
SolidGroup windowBays()
{
    constexpr auto springing = 9.13f;
    constexpr auto foot = 4.577f;

    auto bays = SolidGroup {};
    auto& solids = bays.solids;

    auto window = Panel {.foot = foot,
                         .width = 4.443f,
                         .height = springing + 2.22f - foot,
                         .wall = frontWall};
    solids.add({.shape = archedPanel(window), .colour = glass});
    solids.add({.shape = mouldingAround(
                    {foot, springing, 2.22f, 0.25f, frontWall, 0.47f, window.steps}),
                .colour = chalk});
    solids.add(
        {.shape = mouldingAround(
             {springing, springing, 2.23f, 0.23f, frontWall, 0.532f, window.steps}),
         .colour = mist});

    addBlocks(solids,
              {{{0.f, 14.024f, 37.88f}, {2.89f, 2.62f, 0.12f}, glass},
               {{0.f, 14.031f, 37.95f}, {0.075f, 2.73f, 0.135f}, bronze},
               {{0.f, 12.594f, 38.062f}, {3.704f, 0.233f, 0.76f}, chalk},
               {{0.f, 15.604f, 38.07f}, {3.704f, 0.362f, 0.84f}, chalk},
               {{0.f, 11.572f, 38.287f}, {0.688f, 0.84f, 0.786f}, white},
               {{-1.593f, 14.083f, 38.06f}, {0.293f, 2.756f, 0.6f}, chalk},
               {{1.593f, 14.083f, 38.06f}, {0.293f, 2.756f, 0.6f}, chalk},
               {{0.f, 5.1f, 38.2f}, {4.447f, 0.63f, 0.7f}, chalk},
               {{0.f, 9.207f, 37.97f}, {4.4f, 0.078f, 0.2f}, bronze}});

    for (auto bar = -2; bar <= 2; ++bar)
    {
        auto fromMiddle = (float) bar;
        auto height = 5.881f - 0.27f * fromMiddle * fromMiddle;
        addBlocks(solids,
                  {{{0.827f * fromMiddle, foot + height * 0.5f, 37.96f},
                    {0.068f, height, 0.158f},
                    bronze}});
    }

    for (auto side: {-1.f, 1.f})
        for (auto bay = 0; bay < numBays; ++bay)
            bays.places.add(
                {.centre = {side * (firstWindow + bayWidth * (float) bay), 0.f}});

    return bays;
}

SolidGroup columnsBetweenBays()
{
    auto columns = SolidGroup {};
    addColumn(columns.solids);

    for (auto side: {-1.f, 1.f})
        for (auto bay = 0; bay < numBays; ++bay)
            columns.places.add(
                {.centre = {side * (firstColumn + bayWidth * (float) bay),
                            38.447f}});

    return columns;
}

// The arched niches for the fountains, beside the portico.
SolidGroup niches()
{
    constexpr auto wall = 38.342f;
    constexpr auto springing = 9.39f;
    constexpr auto foot = 4.65f;
    constexpr auto radius = 1.393f;

    auto group = SolidGroup {.places = {{{-17.507f, 0.f}}, {{17.507f, 0.f}}}};
    auto& solids = group.solids;

    addBlocks(solids,
              {{{0.f, 11.96f, 38.036f}, {5.369f, 14.691f, 0.611f}, mist},
               {{0.f, 14.11f, 38.328f}, {4.721f, 3.533f, 0.361f}, chalk},
               {{0.f, 14.11f, 38.542f}, {4.387f, 3.159f, 0.146f}, mist}});
    solids.add({.shape = archedPanel({.foot = foot,
                                      .width = radius * 2.f,
                                      .height = springing + radius - foot,
                                      .wall = wall}),
                .colour = shadow});
    solids.add(
        {.shape = mouldingAround({foot, springing, radius, 0.163f, wall, 0.34f}),
         .colour = chalk});

    return group;
}
} // namespace

void addWings(Landmark& landmark)
{
    auto& solids = landmark.solids;

    for (auto side: {-1.f, 1.f})
    {
        solids.add(Towers::blockBetween({side * 37.013f, frontWall - 0.766f},
                                        44.37f,
                                        1.532f,
                                        belowTheSidewalks,
                                        24.96f,
                                        mist));
        addBlocks(solids,
                  {{{36.84f, 1.77f, 37.893f}, {44.57f, 0.468f, 0.96f}, buff},
                   {{36.84f, 3.434f, 37.893f}, {44.57f, 0.366f, 1.36f}, shadow},
                   {{36.84f, 3.83f, 37.893f}, {44.57f, 0.276f, 2.f}, mist},
                   {{36.84f, 4.4f, 37.893f}, {44.57f, 0.77f, 1.22f}, chalk},
                   {{36.84f, 17.29f, 37.893f}, {44.57f, 0.342f, 1.14f}, chalk},
                   {{36.84f, 18.31f, 37.893f}, {44.57f, 0.187f, 1.48f}, mist},
                   {{36.84f, 19.08f, 37.893f}, {44.57f, 0.35f, 2.46f}, chalk},
                   {{36.84f, 19.49f, 37.893f}, {44.57f, 0.18f, 2.76f}, white},
                   {{36.84f, 21.36f, 37.893f}, {44.57f, 0.23f, 1.76f}, buff},
                   {{36.84f, 24.89f, 37.893f}, {44.57f, 0.42f, 1.38f}, chalk}},
                  side);
    }

    landmark.solidGroups.add(windowBays());
    landmark.solidGroups.add(columnsBetweenBays());
    landmark.solidGroups.add(niches());
}
} // namespace blendiny::Landmarks::PublicLibrary
