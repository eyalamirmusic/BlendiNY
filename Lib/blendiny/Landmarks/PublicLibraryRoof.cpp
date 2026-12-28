#include "PublicLibrary.h"

#include "TierStack.h"

namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto metal = Shapes::SrgbColour {0x77, 0x80, 0x80};
constexpr auto hipMetal = Shapes::SrgbColour {0x8a, 0x88, 0x7f};
constexpr auto ridgeMetal = Shapes::SrgbColour {0x98, 0x9d, 0x92};
constexpr auto skylight = Shapes::SrgbColour {0x54, 0x64, 0x67};
constexpr auto membrane = Shapes::SrgbColour {0x8d, 0x83, 0x76};

void addParapets(eacp::Vector<Solid>& solids)
{
    addBlocks(solids,
              {{{0.f, 32.83f, backWall + 0.4f}, {95.63f, 2.67f, 0.8f}, mist}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{58.29f, 32.f, backWall + 0.4f}, {1.2f, 2.1f, 0.8f}, mist},
                   {{53.f, 32.f, backWall + 0.4f}, {10.6f, 2.1f, 0.8f}, mist},
                   {{58.23f, 28.9f, -2.64f}, {1.28f, 8.3f, 81.41f}, mist}},
                  side);
}

// Over the main reading room, along the back.
void addHipRoof(eacp::Vector<Solid>& solids)
{
    constexpr auto middle = -30.f;
    constexpr auto eave = 34.524f;
    constexpr auto halfWidth = 47.99f;
    constexpr auto halfDepth = 13.82f;
    constexpr auto halfRidge = 34.17f;
    constexpr auto rise = 3.506f;
    constexpr auto ridge = eave + rise;
    constexpr auto numSeams = 13;
    constexpr auto seamSpacing = 2.62f;

    solids.add(
        Towers::blockBetween({0.f, middle}, 95.768f, 26.6f, 31.4f, 34.638f, mist));
    solids.add({.shape = hip({{0.f, eave, middle}, halfWidth * 2.f, halfDepth * 2.f},
                             rise,
                             {halfRidge * 2.f, 0.f}),
                .colour = hipMetal});
    addBlocks(solids,
              {{{0.f, ridge + 0.018f, middle}, {68.46f, 0.257f, 0.392f}, ridgeMetal},
               {{0.f, 34.51f, middle - halfDepth}, {96.14f, 0.254f, 0.25f}, buff},
               {{0.f, 34.51f, middle + halfDepth}, {96.14f, 0.254f, 0.25f}, buff}});

    for (auto side: {-1.f, 1.f})
    {
        addBlocks(solids,
                  {{{halfWidth, 34.51f, middle}, {0.19f, 0.254f, 27.63f}, buff}},
                  side);

        for (auto end: {-1.f, 1.f})
            solids.add(
                {.shape = Beam {{side * halfRidge, ridge, middle},
                                {side * halfWidth, eave, middle + end * halfDepth},
                                0.19f},
                 .colour = ridgeMetal});

        for (auto seam = -numSeams; seam <= numSeams; ++seam)
        {
            auto x = seamSpacing * (float) seam;
            solids.add({.shape = Beam {{x, eave + 0.05f, middle + side * halfDepth},
                                       {x, ridge + 0.022f, middle},
                                       0.08f},
                        .colour = metal});
        }
    }
}

// Over the catalogue room, crosswise to the reading room.
void addGabledSkylight(eacp::Vector<Solid>& solids)
{
    constexpr auto middle = -5.37f;
    constexpr auto eave = 33.21f;
    constexpr auto rise = 3.45f;
    constexpr auto halfWidth = 12.2f;
    constexpr auto ribSpacing = 1.731f;
    constexpr auto numRibs = 6;

    solids.add(Towers::blockBetween(
        {0.f, -6.431f}, 116.68f, 24.719f, 31.4f, 33.819f, buff));
    solids.add({.shape = gable({{0.f, eave, middle}, halfWidth * 2.f, 22.2f},
                               rise,
                               Ridge::outwards),
                .colour = metal});
    solids.add({.shape = gable({{0.f, eave - 0.05f, middle}, halfWidth * 2.f, 22.6f},
                               rise,
                               Ridge::outwards),
                .colour = mist});

    for (auto side: {-1.f, 1.f})
        for (auto rib = -numRibs; rib <= numRibs; ++rib)
        {
            auto z = middle + ribSpacing * (float) rib;
            solids.add({.shape = Beam {{side * halfWidth, eave + 0.03f, z},
                                       {0.f, eave + rise + 0.03f, z},
                                       0.146f},
                        .colour = metal});
        }
}

// Over the two storeys behind the front.
void addFrontRoofs(Landmark& landmark)
{
    auto& solids = landmark.solids;

    solids.add(Towers::blockBetween({0.f, 7.87f}, 22.9f, 4.53f, 24.6f, 33.3f, mist));
    solids.add(
        Towers::blockBetween({0.f, 7.441f}, 22.98f, 3.58f, 33.2f, 33.615f, buff));
    solids.add(
        Towers::blockBetween({0.f, 15.6f}, 12.2f, 12.3f, 24.6f, 29.564f, mist));
    solids.add(Towers::blockBetween({0.f, 29.6f}, 12.f, 15.9f, 24.6f, 25.49f, buff));

    for (auto side: {-1.f, 1.f})
    {
        addBlocks(solids,
                  {{{35.18f, 28.68f, 8.115f}, {47.3f, 8.16f, 1.85f}, mist},
                   {{12.91f, 25.f, 22.924f}, {13.9f, 0.86f, 27.5f}, buff},
                   {{31.f, 25.1f, 23.4f}, {28.4f, 0.97f, 28.4f}, membrane},
                   {{31.f, 25.752f, 36.6f}, {28.6f, 0.521f, 0.409f}, mist},
                   {{16.839f, 25.741f, 23.f}, {0.46f, 0.531f, 27.f}, mist}},
                  side);

        for (auto x: {24.05f, 31.42f, 38.74f})
        {
            addBlocks(solids,
                      {{{x, 25.872f, 20.271f}, {3.145f, 0.782f, 5.01f}, buff}},
                      side);
            solids.add({.shape = gable({{side * x, 26.2f, 20.271f}, 3.3f, 5.05f},
                                       0.6f,
                                       Ridge::outwards),
                        .colour = skylight});
        }
    }
}
} // namespace

void addRoof(Landmark& landmark)
{
    addParapets(landmark.solids);
    addHipRoof(landmark.solids);
    addGabledSkylight(landmark.solids);
    addFrontRoofs(landmark);
}
} // namespace blendiny::Landmarks::PublicLibrary
