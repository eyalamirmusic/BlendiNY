#include "Metropolitan.h"

#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::Metropolitan
{
namespace
{
// The plan, heights and colours are from districts/met.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto granite = Shapes::SrgbColour {0x96, 0x8e, 0x84};

// Three flights up to the doors. A walker stops at the lowest step.
void addSteps(Landmark& landmark)
{
    constexpr auto stepsPerFlight = 7;
    constexpr auto numSteps = 3 * stepsPerFlight;
    constexpr auto riser = 0.172f;
    constexpr auto tread = 0.48f;
    constexpr auto rest = 1.18f;
    constexpr auto landing = 3.656f;
    constexpr auto wall = 84.2f;
    constexpr auto width = 42.91f;

    auto addPart = [&](float x, float across, float from, float to, float top)
    {
        landmark.solids.add(Towers::blockBetween({x, (from + to) * 0.5f},
                                                 across,
                                                 to - from,
                                                 belowThePlaza,
                                                 top,
                                                 across == width ? granite : pale));
    };

    auto front = 90.62f;
    auto flightBack = front;
    addPart(0.f, 42.99f, wall, front, landing);

    for (auto step = 1; step <= numSteps; ++step)
    {
        auto endsFlight = step % stepsPerFlight == 0;
        auto back = front;
        auto top = landing - (float) step * riser;
        front += tread + (endsFlight && step < numSteps ? rest : 0.f);
        addPart(0.f, width, back, front, top);

        if (!endsFlight)
            continue;

        for (auto side: {-21.47f, 21.47f})
            addPart(side, 0.61f, flightBack, front, top + 1.2f);

        flightBack = front;
    }

    landmark.streetWalls.add(Towers::block(-21.775f, wall, 21.775f, front));
}

void addShoulderOfSteps(Landmark& landmark, float side)
{
    auto middle = World::PointXZ {side * 26.81f, 88.24f};
    landmark.solids.add(
        Towers::blockBetween(middle, 10.58f, 4.71f, belowThePlaza, 3.75f, stone));
    addBlocks(landmark.solids,
              {{{26.81f, 3.74f, 88.33f}, {10.84f, 0.22f, 4.88f}, pale}},
              side);
    landmark.streetWalls.add(Towers::centredBlock(middle, 10.84f, 5.1f));
}

void addPools(Landmark& landmark)
{
    constexpr auto width = 15.47f;
    constexpr auto benches = World::PointXZ {17.71f, 9.18f};
    constexpr auto rim = Shapes::SrgbColour {0x4c, 0x45, 0x42};
    constexpr auto water = Shapes::SrgbColour {0x3e, 0x50, 0x57};

    auto pools = SolidGroup {.places = {{{-37.7f, 99.9f}}, {{37.7f, 99.9f}}}};
    auto& solids = pools.solids;
    solids.add(Towers::blockBetween({}, width, width, belowThePlaza, 0.49f, rim));
    solids.add(
        Towers::blockBetween({}, benches.x, 8.88f, belowThePlaza, 0.44f, granite));
    solids.add(
        {.shape = Lathe {{{0.4f, 6.94f}, {0.53f, 6.94f}}, 48}, .colour = water});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{7.57f, 0.46f, 0.f}, {0.33f, 0.14f, width}, dark},
                   {{8.46f, 0.547f, 0.f}, {0.79f, 0.12f, benches.z}, cream}},
                  side);

    for (auto& place: pools.places)
    {
        landmark.streetWalls.add(Towers::centredBlock(place.centre, width, width));
        landmark.streetWalls.add(
            Towers::centredBlock(place.centre, benches.x, benches.z));
    }

    landmark.solidGroups.add(std::move(pools));
}
} // namespace

void addPlaza(Landmark& landmark)
{
    addSteps(landmark);
    addPools(landmark);

    for (auto side: {-1.f, 1.f})
        addShoulderOfSteps(landmark, side);
}
} // namespace blendiny::Landmarks::Metropolitan
