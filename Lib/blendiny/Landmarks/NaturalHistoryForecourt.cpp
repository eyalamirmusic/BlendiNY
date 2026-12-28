#include "Metropolitan.h"
#include "NaturalHistory.h"
#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto sidewalk = 3.094f;
constexpr auto landing = 5.822f;
constexpr auto flightLength = 5.76f;

constexpr auto lowerFlightFront = 122.f;
constexpr auto lowerFlightWidth = 42.9f;
constexpr auto upperFlightFront = 108.78f;
constexpr auto upperFlightWidth = 14.08f;

struct Flight
{
    float front = 0.f;
    float width = 0.f;
    float foot = 0.f;
    float top = 0.f;
};

void addFlight(eacp::Vector<Solid>& solids, const Flight& flight)
{
    constexpr auto numSteps = 16;
    constexpr auto tread = flightLength / (float) numSteps;
    constexpr auto overlap = 0.008f;

    for (auto step = 0; step < numSteps; ++step)
    {
        auto share = (float) (step + 1) / (float) numSteps;
        auto colour = step % 3 == 2 ? Shapes::SrgbColour {0xc8, 0xbf, 0xb1}
                                    : Shapes::SrgbColour {0xcc, 0xc4, 0xb8};
        solids.add(
            Towers::blockBetween({0.f, flight.front - ((float) step + 0.5f) * tread},
                                 flight.width,
                                 tread + overlap,
                                 belowTheGround,
                                 flight.foot + (flight.top - flight.foot) * share,
                                 colour));
    }
}

void addFlagpole(eacp::Vector<Solid>& solids)
{
    constexpr auto pole = Shapes::SrgbColour {0xb2, 0xa6, 0x8c};
    constexpr auto top = landing + 22.05f;

    solids.add({.shape = Lathe {.profile = {{landing - 0.05f, 0.72f},
                                            {landing + 0.413f, 0.72f},
                                            {landing + 0.887f, 0.5f},
                                            {landing + 1.2f, 0.1f}},
                                .sides = 12},
                .colour = bronze});
    solids.add({.shape = Lathe {.profile = {{landing + 1.1f, 0.083f},
                                            {top, 0.06f},
                                            {top + 0.1f, 0.138f},
                                            {top + 0.23f, 0.05f}},
                                .sides = 6},
                .colour = pole});
}
} // namespace

void addForecourt(Landmark& landmark)
{
    auto court = SolidGroup {};
    court.places.add({{memorialAxis, 0.f}, 0.f});
    auto& solids = court.solids;

    solids.add(Towers::blockBetween(
        {0.f, 112.506f}, 43.18f, 7.452f, belowTheGround, landing, granite));
    addFlight(solids, {lowerFlightFront, lowerFlightWidth, sidewalk, landing});
    addFlight(solids, {upperFlightFront, upperFlightWidth, landing, memorialFloor});

    auto poles = SolidGroup {};
    addFlagpole(poles.solids);

    for (auto side: {-1.f, 1.f})
    {
        solids.add(Towers::blockBetween({side * 22.09f, 115.16f},
                                        1.47f,
                                        13.78f,
                                        belowTheGround,
                                        landing + 0.88f,
                                        granite));
        solids.add(Towers::blockBetween({side * 14.572f, 104.85f},
                                        14.988f,
                                        7.9f,
                                        belowTheGround,
                                        memorialFloor - 0.28f,
                                        granite));
        Metropolitan::addBlocks(
            solids,
            {{{22.1f, landing + 0.983f, 115.16f}, {1.595f, 0.206f, 14.f}, stone},
             {{14.57f, memorialFloor - 0.135f, 104.93f},
              {15.1f, 0.315f, 8.07f},
              stone},
             {{12.f, landing + 0.435f, 109.33f}, {4.15f, 0.167f, 0.89f}, paleStone},
             {{12.f, landing + 0.17f, 109.31f}, {3.6f, 0.4f, 0.61f}, shadedStone},
             {{17.52f, landing + 0.435f, 109.33f},
              {4.15f, 0.167f, 0.89f},
              paleStone},
             {{17.52f, landing + 0.17f, 109.31f}, {3.6f, 0.4f, 0.61f}, shadedStone}},
            side);
        poles.places.add({{memorialAxis + side * 19.42f, 111.6f}, 0.f});
    }

    landmark.solidGroups.add(std::move(court));
    landmark.solidGroups.add(std::move(poles));

    auto addStreetWall = [&](float halfWidth, float back, float front)
    {
        landmark.streetWalls.add(Towers::block(
            memorialAxis - halfWidth, back, memorialAxis + halfWidth, front));
    };

    addStreetWall(22.066f, 100.9f, 108.8f);
    addStreetWall(22.825f, 108.27f, lowerFlightFront);
}
} // namespace blendiny::Landmarks::NaturalHistory
