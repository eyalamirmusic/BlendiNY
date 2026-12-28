#include "EmpireStateCrown.h"
#include "SpireCore.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <utility>

namespace blendiny::Landmarks
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

// The sizes and colours are from districts/empire.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto nickel = SrgbColour {0xbc, 0xbf, 0xc0};
constexpr auto chrome = SrgbColour {0xb7, 0xb7, 0xb2};
constexpr auto silver = SrgbColour {0xba, 0xbb, 0xb9};
constexpr auto grey = SrgbColour {0x85, 0x8b, 0x90};
constexpr auto alloy = SrgbColour {0x9d, 0xa0, 0x9e};
constexpr auto innerWingMetal = SrgbColour {0xb2, 0xb5, 0xb3};
constexpr auto middleWingMetal = SrgbColour {0x9e, 0xa4, 0xa5};
constexpr auto tealGlass = SrgbColour {0x49, 0x59, 0x61};
constexpr auto antennaSteel = SrgbColour {0xb3, 0xb0, 0xa6};
constexpr auto darkSteel = SrgbColour {0x6c, 0x6c, 0x6b};
constexpr auto platformSteel = SrgbColour {0x6a, 0x6a, 0x66};

constexpr auto observatoryDeck = 320.04f;
constexpr auto shaftBottom = 328.84f;
constexpr auto drumTop = 380.804f;
constexpr auto glassTop = 383.644f;

constexpr auto antennaSides = 12;
constexpr auto numFaces = 4;
constexpr auto diagonal = eacp::Maths::radians(45.f);

Slab plate(float centre, float width, float bottom, float top)
{
    auto left = centre - width * 0.5f;
    auto right = centre + width * 0.5f;

    return {.outline = {{left, bottom}, {right, bottom}, {right, top}, {left, top}}};
}

Slab between(Slab slab, float back, float front)
{
    slab.back = back;
    slab.front = front;
    return slab;
}

Slab box(float width, float depth, float bottom, float top)
{
    return between(plate(0.f, width, bottom, top), -depth * 0.5f, depth * 0.5f);
}

Lathe post(Lathe::Ring bottom, Lathe::Ring top, int sides = 24)
{
    return {.profile = {bottom, top}, .sides = sides};
}

Lathe disc(float bottom, float radius, float thickness, int sides = 24)
{
    return post({bottom, radius}, {bottom + thickness, radius}, sides);
}

struct Crown
{
    void addToFaces(Slab slab, SrgbColour colour)
    {
        solids.add({std::move(slab), colour, numFaces});
    }

    void addToDiagonals(Slab slab, SrgbColour colour)
    {
        solids.add({std::move(slab), colour, numFaces, diagonal});
    }

    // The bar's ends are those of the copy that faces downtown.
    void addBarsToFaces(const ThinBar& bar)
    {
        for (auto face = 0; face < numFaces; ++face)
        {
            auto turn =
                eacp::Maths::radians(360.f * (float) face / (float) numFaces);

            auto turned = [&](const Vec3& point)
            {
                auto [x, z] = Frame {{}, turn}.toWorld({point.x, point.z});
                return Vec3 {x, point.y, z};
            };

            auto& added = thinBars.add(bar);
            added.from = turned(bar.from);
            added.to = turned(bar.to);
            added.facing = turned({0.f, 0.f, 1.f});
        }
    }

    void addSteps()
    {
        struct Step
        {
            float width;
            float depth;
            float height;
            SrgbColour colour;
        };

        constexpr auto steps =
            std::array {Step {26.3f, 19.1f, 3.65f, empireStateLimestone},
                        Step {22.7f, 17.16f, 1.72f, nickel},
                        Step {19.1f, 15.22f, 1.72f, nickel},
                        Step {15.5f, 13.28f, 1.72f, nickel}};

        constexpr auto bandReach = 0.19f;
        constexpr auto trimReach = 0.78f;
        constexpr auto halfTrim = 0.09f;

        auto bottom = observatoryDeck;

        for (auto& [width, depth, height, colour]: steps)
        {
            auto bandMiddle = bottom + height * 0.51f;
            auto halfBand = height * 0.235f;
            auto trimMiddle = bottom + height * 0.89f;

            solids.add({box(width, depth, bottom, bottom + height), colour});
            solids.add({box(width + bandReach,
                            depth + bandReach,
                            bandMiddle - halfBand,
                            bandMiddle + halfBand),
                        tealGlass});
            solids.add({box(width + trimReach,
                            depth + trimReach,
                            trimMiddle - halfTrim,
                            trimMiddle + halfTrim),
                        silver});

            bottom += height;
        }
    }

    void addShaft()
    {
        solids.add({post({shaftBottom, 5.72f}, {375.6f, 5.42f}), tealGlass});
        addToFaces(between(plate(0.f, 5.42f, 329.33f, 375.33f), 4.9f, 5.64f),
                   tealGlass);

        constexpr auto behindTheGlass = 5.6f;
        constexpr auto barSpacing = 1.36f;

        for (auto bar = -2; bar <= 2; ++bar)
        {
            auto centre = barSpacing * (float) bar;
            addToFaces(between(plate(centre, 0.108f, 329.26f, 375.26f),
                               behindTheGlass,
                               5.83f),
                       nickel);
        }

        constexpr auto lineSpacing = 2.7f;
        constexpr auto halfLine = 0.051f;

        for (auto line = 1; line <= 16; ++line)
        {
            auto height = shaftBottom + lineSpacing * (float) line;
            addToFaces(
                between(plate(0.f, 5.51f, height - halfLine, height + halfLine),
                        behindTheGlass,
                        5.82f),
                nickel);
        }
    }

    void addWing(float front, float width, float top, SrgbColour colour)
    {
        constexpr auto depth = 1.6f;
        constexpr auto halfTip = 0.72f;
        auto side = width * 0.5f;
        auto shoulder = top - 2.f;

        addToDiagonals({.outline = {{-side, shaftBottom},
                                    {side, shaftBottom},
                                    {side, shoulder},
                                    {halfTip, top},
                                    {-halfTip, top},
                                    {-side, shoulder}},
                        .back = front - depth,
                        .front = front},
                       colour);
    }

    void addCorners()
    {
        addToDiagonals(between(plate(0.f, 4.28f, 328.98f, 375.54f), 4.035f, 6.185f),
                       alloy);
        addToDiagonals(between(plate(0.f, 0.24f, 329.5f, 374.5f), 6.04f, 6.34f),
                       grey);

        addWing(7.47f, 4.32f, 357.2f, innerWingMetal);
        addWing(8.96f, 4.02f, 347.7f, middleWingMetal);
        addWing(10.1f, 3.9f, 338.8f, nickel);
    }

    void addDome()
    {
        solids.add({post({375.5f, 6.24f}, {drumTop, 6.24f}), grey});
        solids.add({post({drumTop, 6.05f}, {glassTop, 6.05f}), tealGlass});
        solids.add({post({glassTop, 5.22f}, {385.f, 4.66f}), nickel});
        solids.add({post({385.f, 4.66f}, {390.2f, 2.19f}), grey});

        constexpr auto rings = std::array {Lathe::Ring {374.9f, 6.44f},
                                           Lathe::Ring {375.38f, 6.44f},
                                           Lathe::Ring {376.f, 6.44f},
                                           Lathe::Ring {377.28f, 6.44f},
                                           Lathe::Ring {379.13f, 6.44f},
                                           Lathe::Ring {380.687f, 6.44f},
                                           Lathe::Ring {383.505f, 6.44f},
                                           Lathe::Ring {384.94f, 5.04f},
                                           Lathe::Ring {385.32f, 5.04f},
                                           Lathe::Ring {390.02f, 2.55f}};

        for (auto& [height, radius]: rings)
            solids.add({disc(height, radius, 0.265f), nickel});

        constexpr auto numMullions = 24;
        solids.add({between(plate(0.f, 0.168f, 380.774f, 383.666f), 5.95f, 6.11f),
                    nickel,
                    numMullions});
    }

    void addLattice()
    {
        constexpr auto bottom = 393.1f;
        constexpr auto top = 414.1f;
        constexpr auto halfWidth = 1.035f;
        constexpr auto cornerDistance = 1.042f;
        constexpr auto insideTheLowestPlatform = 392.85f;
        constexpr auto insideTheTopPlatform = 413.84f;

        addBarsToFaces(
            {.from = {cornerDistance, insideTheLowestPlatform, cornerDistance},
             .to = {cornerDistance, insideTheTopPlatform, cornerDistance},
             .thickness = 0.169f,
             .colour = chrome});

        constexpr auto numBraces = 6;
        constexpr auto rise = (top - bottom) / (float) numBraces;

        for (auto brace = 0; brace < numBraces; ++brace)
        {
            auto low = bottom + rise * (float) brace;
            auto side = brace % 2 == 1 ? 1.f : -1.f;
            auto outwards = 1.012f + side * 0.051f;

            addBarsToFaces({.from = {side * halfWidth, low, outwards},
                            .to = {-side * halfWidth, low + rise, outwards},
                            .thickness = 0.078f,
                            .colour = side > 0.f ? grey : silver});
        }
    }

    void addAntennaPart(eacp::Vector<Lathe::Ring> profile, SrgbColour colour)
    {
        addSpireCore(thinBars, profile, colour);
        solids.add({Lathe {std::move(profile), antennaSides}, colour});
    }

    void addAntenna()
    {
        constexpr auto tip = 443.179f;

        solids.add(
            {post({390.2f, 2.13f}, {393.1f, 1.25f}, antennaSides), antennaSteel});
        addAntennaPart({{393.1f, 0.553f}, {414.1f, 0.476f}}, darkSteel);
        addAntennaPart({{414.1f, 1.1f}, {417.f, 0.78f}}, antennaSteel);
        addAntennaPart({{417.f, 0.78f}, {432.4f, 0.57f}}, darkSteel);
        addAntennaPart({{432.4f, 0.57f}, {440.f, 0.25f}, {tip, 0.12f}},
                       antennaSteel);

        constexpr auto platforms = std::array {Lathe::Ring {392.79f, 2.094f},
                                               Lathe::Ring {403.61f, 2.094f},
                                               Lathe::Ring {413.77f, 2.094f},
                                               Lathe::Ring {416.42f, 1.31f}};

        for (auto& [height, radius]: platforms)
            solids.add({disc(height, radius, 0.131f, 16), platformSteel});

        addLattice();
    }

    eacp::Vector<Solid> solids;
    eacp::Vector<ThinBar> thinBars;
};
} // namespace

CrownParts empireStateCrown()
{
    auto crown = Crown {};
    crown.addSteps();
    crown.addShaft();
    crown.addCorners();
    crown.addDome();
    crown.addAntenna();

    return {std::move(crown.solids), std::move(crown.thinBars)};
}
} // namespace blendiny::Landmarks
