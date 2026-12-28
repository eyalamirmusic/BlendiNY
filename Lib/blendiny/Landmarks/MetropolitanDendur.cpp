#include "Metropolitan.h"

#include "TierStack.h"

#include <cmath>

namespace blendiny::Landmarks::Metropolitan
{
namespace
{
// The plan, heights and colours are from districts/metDendur.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto hallStone = Shapes::SrgbColour {0xbe, 0xb2, 0x9e};
constexpr auto hallFloor = 3.656f;
constexpr auto hallCeiling = 17.768f;

// Of the glass, from the uptown side.
constexpr auto glassFoot = 146.913f;
constexpr auto glassHead = 142.416f;
constexpr auto glassTowardsPark = -10.7f;
constexpr auto glassTowardsFifth = 49.495f;

float glassAt(float height)
{
    auto share = (height - hallFloor) / (hallCeiling - hallFloor);
    return std::lerp(glassFoot, glassHead, share);
}

void addHall(eacp::Vector<Solid>& solids)
{
    constexpr auto south = 114.f;
    constexpr auto wallTowardsPark = -11.4f;
    constexpr auto wallTowardsFifth = 49.8f;
    constexpr auto paneDepth = 0.5f;
    constexpr auto behindTheGlass = 0.15f;

    auto plinth = World::Ring {{south, wallTowardsFifth},
                               {147.13f, wallTowardsFifth},
                               {147.36f, wallTowardsPark},
                               {south, wallTowardsPark}};
    solids.add({.shape = Frustum {.bottom = belowThePlaza,
                                  .top = hallFloor,
                                  .lower = plinth,
                                  .upper = plinth},
                .colour = stone});

    solids.add({.shape = Frustum {.bottom = hallFloor,
                                  .top = hallCeiling,
                                  .lower = Towers::block(south,
                                                         wallTowardsPark,
                                                         glassFoot - behindTheGlass,
                                                         wallTowardsFifth),
                                  .upper = Towers::block(south,
                                                         wallTowardsPark,
                                                         glassHead - behindTheGlass,
                                                         wallTowardsFifth)},
                .colour = hallStone});
    solids.add({.shape = Frustum {.bottom = hallFloor,
                                  .top = hallCeiling,
                                  .lower = Towers::block(glassFoot - paneDepth,
                                                         glassTowardsPark,
                                                         glassFoot,
                                                         glassTowardsFifth),
                                  .upper = Towers::block(glassHead - paneDepth,
                                                         glassTowardsPark,
                                                         glassHead,
                                                         glassTowardsFifth)},
                .colour = glass});
}

void addGlazing(Landmark& landmark)
{
    constexpr auto numPanes = 20;
    constexpr auto numRows = 6;
    constexpr auto middle = 19.381f;
    constexpr auto uptown = eacp::Maths::Vec3 {1.f, 0.3f, 0.f};

    addBlocks(landmark.solids,
              {{{146.451f, 3.96f, middle}, {0.903f, 0.607f, 60.212f}, cream},
               {{146.459f, 4.297f, middle}, {0.997f, 0.074f, 60.163f}, pale},
               {{147.29f, 3.46f, middle}, {0.434f, 0.46f, 60.236f}, trim},
               {{142.536f, 17.6f, middle}, {0.382f, 0.7f, 60.434f}, cream}});

    for (auto index = 0; index <= numPanes; ++index)
    {
        auto z = std::lerp(glassTowardsPark + 0.1f,
                           glassTowardsFifth - 0.1f,
                           (float) index / (float) numPanes);
        addGlazingBar(landmark,
                      {glassFoot, hallFloor, z},
                      {glassHead, hallCeiling, z},
                      0.2f,
                      uptown);
    }

    for (auto row = 1; row < numRows; ++row)
    {
        auto height =
            std::lerp(hallFloor, hallCeiling, (float) row / (float) numRows);
        auto x = glassAt(height);
        addGlazingBar(landmark,
                      {x, height, glassTowardsPark},
                      {x, height, glassTowardsFifth},
                      0.16f,
                      uptown);
    }
}

// Six ridges of glass over the galleries and the hall.
void addShed(Landmark& landmark)
{
    constexpr auto roofTrim = Shapes::SrgbColour {0x93, 0x8b, 0x80};
    constexpr auto metal = Shapes::SrgbColour {0xb4, 0xb0, 0xa6};
    constexpr auto parkGlass = Shapes::SrgbColour {0x73, 0x7f, 0x84};
    constexpr auto avenueGlass = Shapes::SrgbColour {0x93, 0x8d, 0x83};
    constexpr auto numRidges = 6;
    constexpr auto south = 94.21f;
    constexpr auto north = 142.15f;
    constexpr auto middle = (south + north) * 0.5f;
    constexpr auto eaves = 18.2f;
    constexpr auto ridge = 19.36f;
    constexpr auto halfSpan = 4.75f;
    constexpr auto barSpacing = 4.f;
    constexpr auto numBars = 11;

    auto& solids = landmark.solids;
    addBlocks(solids,
              {{{103.726f, 14.965f, 19.01f}, {20.629f, 5.77f, 61.63f}, hallStone},
               {{118.047f, 18.011f, 19.138f}, {49.242f, 0.431f, 60.977f}, roofTrim},
               {{118.107f, 17.712f, -11.441f}, {49.051f, 0.874f, 0.67f}, metal},
               {{118.107f, 17.712f, 49.632f}, {49.051f, 0.874f, 0.67f}, metal},
               {{93.391f, 17.977f, 19.114f}, {0.338f, 0.603f, 61.268f}, metal},
               {{142.673f, 17.977f, 19.114f}, {0.338f, 0.603f, 61.268f}, metal}});

    for (auto index = 0; index < numRidges; ++index)
    {
        auto z = -5.828f + 10.002f * (float) index;
        auto ridgeLine = Towers::block(south, z, north, z);

        solids.add(
            {.shape = Frustum {.bottom = eaves,
                               .top = ridge,
                               .lower = Towers::block(south, z - halfSpan, north, z),
                               .upper = ridgeLine},
             .colour = parkGlass});
        solids.add(
            {.shape = Frustum {.bottom = eaves,
                               .top = ridge,
                               .lower = Towers::block(south, z, north, z + halfSpan),
                               .upper = ridgeLine},
             .colour = avenueGlass});
        addBlocks(
            solids,
            {{{middle, 19.381f, z}, {47.958f, 0.126f, 0.178f}, roofTrim},
             {{middle, 18.326f, z - 4.971f}, {47.92f, 0.181f, 0.521f}, metal}});

        for (auto bar = 0; bar < numBars; ++bar)
            for (auto side: {-1.f, 1.f})
            {
                auto x = middle + barSpacing * (float) (bar - numBars / 2);
                addGlazingBar(landmark,
                              {x, eaves, z + side * halfSpan},
                              {x, ridge, z},
                              0.1f,
                              {0.f, halfSpan, side * (ridge - eaves)});
            }
    }
}
} // namespace

void addDendurHall(Landmark& landmark)
{
    addHall(landmark.solids);
    addGlazing(landmark);
    addShed(landmark);
}
} // namespace blendiny::Landmarks::Metropolitan
