#include "PublicLibrary.h"

#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto terraceTop = 1.528f;
constexpr auto terraceFront = 66.244f;
constexpr auto halfTerrace = 59.629f;

// Steps down towards Fifth Avenue.
struct Flight
{
    int numTreads = 0;

    // Where the first tread starts, at the height the flight comes down from.
    float back = 0.f;
    float top = 0.f;

    float foot = 0.f;
    float depth = 0.f;
    float halfWidth = 0.f;
};

constexpr auto lowerFlight = Flight {.numTreads = 9,
                                     .back = terraceFront,
                                     .top = 1.53f,
                                     .foot = 0.f,
                                     .depth = 3.94f,
                                     .halfWidth = 15.682f};

constexpr auto upperFlight = Flight {.numTreads = 18,
                                     .back = 46.409f,
                                     .top = 4.608f,
                                     .foot = terraceTop,
                                     .depth = 7.6f,
                                     .halfWidth = 14.325f};

// Every step lies under all those above it.
void addFlight(eacp::Vector<Solid>& solids, const Flight& flight)
{
    constexpr auto sunk = 0.6f;
    constexpr auto behind = 0.2f;

    for (auto tread = 0; tread < flight.numTreads; ++tread)
    {
        auto down = (float) tread / (float) flight.numTreads;
        auto front = (float) (tread + 1) / (float) flight.numTreads;
        auto depth = flight.depth * front + behind;

        solids.add(
            Towers::blockBetween({0.f, flight.back - behind + depth * 0.5f},
                                 flight.halfWidth * 2.f,
                                 depth,
                                 flight.foot - sunk,
                                 flight.top + (flight.foot - flight.top) * down,
                                 tread % 2 == 0 ? chalk : mist));
    }
}

void addTerraceFloor(eacp::Vector<Solid>& solids)
{
    constexpr auto back = 37.736f;

    solids.add(Towers::blockBetween({0.f, (back + terraceFront) * 0.5f},
                                    halfTerrace * 2.f,
                                    terraceFront - back,
                                    belowTheSidewalks,
                                    terraceTop,
                                    mist));
}

// The low walls that hold the steps on both sides.
void addCheekWalls(eacp::Vector<Solid>& solids)
{
    for (auto side: {-1.f, 1.f})
    {
        addBlocks(solids,
                  {{{15.352f, 3.157f, 49.085f}, {2.214f, 3.507f, 12.816f}, mist},
                   {{15.352f, 4.991f, 49.14f}, {2.428f, 0.236f, 12.991f}, chalk}},
                  side);
        solids.add({.shape = Beam {{side * 15.7f, 1.55f, terraceFront - 0.05f},
                                   {side * 15.7f, 0.1f, 70.05f},
                                   0.32f},
                    .colour = chalk});
    }
}

SolidGroup urns()
{
    constexpr auto foot = 5.921f;
    constexpr auto carved = Shapes::SrgbColour {0xd3, 0xc6, 0xb4};

    auto group = SolidGroup {};
    addBlocks(group.solids,
              {{{0.f, 5.47f, 0.f}, {1.569f, 0.95f, 1.679f}, mist},
               {{0.f, 5.21f, 0.f}, {1.695f, 0.2f, 1.814f}, buff},
               {{0.f, 5.83f, 0.f}, {1.812f, 0.2f, 1.876f}, chalk}});
    group.solids.add({.shape = Lathe {.profile = {{foot - 0.02f, 0.74f},
                                                  {foot + 0.186f, 0.684f},
                                                  {foot + 0.344f, 0.26f},
                                                  {foot + 0.504f, 0.424f},
                                                  {foot + 0.724f, 0.716f},
                                                  {foot + 1.105f, 0.8f},
                                                  {foot + 1.273f, 0.915f},
                                                  {foot + 1.332f, 0.723f}},
                                      .sides = 12},
                      .colour = carved});

    constexpr auto clearOfThePortico = 15.86f;

    for (auto side: {-1.f, 1.f})
    {
        group.places.add({{side * clearOfThePortico, 44.128f}, 0.f});
        group.places.add({{side * 15.282f, 54.07f}, 0.f});
    }

    return group;
}

void addBalustrade(Landmark& landmark)
{
    constexpr auto wall = 65.839f;
    constexpr auto middle = 37.87f;
    constexpr auto numPosts = 65;
    constexpr auto postsPerPier = 8;

    auto& solids = landmark.solids;

    for (auto side: {-1.f, 1.f})
    {
        addBlocks(solids,
                  {{{middle, 1.8f, wall}, {43.193f, 0.588f, 0.624f}, buff},
                   {{middle, 2.105f, wall}, {43.134f, 0.113f, 0.691f}, mist},
                   {{middle, 2.6f, wall}, {43.193f, 0.24f, 0.727f}, mist},
                   {{middle, 2.753f, wall}, {43.188f, 0.068f, 0.771f}, chalk}},
                  side);

        for (auto post = 0; post < numPosts; ++post)
        {
            auto x = side * (17.038f + 0.657f * (float) post);

            if (post % postsPerPier == 0)
                addBlocks(solids,
                          {{{x, 2.31f, wall}, {0.553f, 0.556f, 0.52f}, mist}});
            else
                landmark.thinBars.add({.from = {x, 2.1f, wall},
                                       .to = {x, 2.55f, wall},
                                       .thickness = 0.2f,
                                       .farThickness = std::nullopt,
                                       .colour = mist,
                                       .isRound = true,
                                       .facing = {0.f, 0.f, 1.f}});
        }
    }
}

// Those of the lower flight and, in two pairs, of the upper one.
void addHandrails(eacp::Vector<ThinBar>& bars)
{
    constexpr auto brass = Shapes::SrgbColour {0xb2, 0x8a, 0x54};
    constexpr auto numPosts = 5;

    auto addRail = [&](float x, const Flight& flight)
    {
        constexpr auto height = 0.98f;

        auto addBar = [&](const eacp::Maths::Vec3& from,
                          const eacp::Maths::Vec3& to,
                          float thickness)
        {
            bars.add({.from = from,
                      .to = to,
                      .thickness = thickness,
                      .farThickness = 0.f,
                      .colour = brass,
                      .isRound = true,
                      .facing = {0.f, 0.f, 1.f}});
        };

        auto footAt = [&](float along)
        {
            return eacp::Maths::Vec3 {x,
                                      flight.top
                                          + (flight.foot - flight.top) * along,
                                      flight.back + flight.depth * along};
        };

        auto up = eacp::Maths::Vec3 {0.f, height, 0.f};
        addBar(footAt(0.f) + up, footAt(1.f) + up, 0.09f);

        for (auto post = 0; post < numPosts; ++post)
        {
            auto foot = footAt((float) post / (float) (numPosts - 1));
            addBar(foot - up * 0.2f, foot + up, 0.07f);
        }
    };

    for (auto side: {-1.f, 1.f})
    {
        addRail(side * 2.998f, upperFlight);
        addRail(side * 9.42f, upperFlight);
        addRail(side * 1.64f, lowerFlight);
    }
}
} // namespace

void addTerrace(Landmark& landmark)
{
    constexpr auto halfSteps = 15.87f;
    constexpr auto footOfSteps = 70.19f;

    auto& solids = landmark.solids;
    addTerraceFloor(solids);
    addFlight(solids, lowerFlight);
    addFlight(solids, upperFlight);
    addCheekWalls(solids);
    addBalustrade(landmark);
    addHandrails(landmark.thinBars);
    landmark.solidGroups.add(urns());

    landmark.streetWalls.add(
        Towers::block(-halfTerrace, 37.f, halfTerrace, terraceFront));
    landmark.streetWalls.add(
        Towers::block(-halfSteps, terraceFront - 1.f, halfSteps, footOfSteps));
}
} // namespace blendiny::Landmarks::PublicLibrary
