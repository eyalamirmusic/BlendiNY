#include "Guggenheim.h"

#include <cmath>
#include <numbers>

namespace blendiny::Landmarks::Guggenheim
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

// The plan, heights and colours are from districts/guggenheim.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto numTurns = 6;
constexpr auto pitch = 3.64f;
constexpr auto edgesPerTurn = 48;

constexpr auto bandFoot = 0.29f;
constexpr auto bandTop = 3.385f;
constexpr auto bandLean = 0.58f;

constexpr auto parapetTop = 26.71f;
constexpr auto parapetRadius = 19.04f;
constexpr auto rotundaRoof = 25.41f;

constexpr auto domeRadius = 9.4f;
constexpr auto domeTop = 29.14f;
constexpr auto oculusRadius = 1.14f;

// The foot of the outer wall after so many turns, counted from the side of 89th
// Street.
struct SpiralPoint
{
    float radius() const { return 15.25f + 0.616f * turns; }
    float height() const { return 0.522f + pitch * turns; }

    Vec3 outwards() const
    {
        auto angle = std::numbers::pi_v<float> * (1.f + 2.f * turns);
        return {std::cos(angle), 0.f, std::sin(angle)};
    }

    Vec3 at(float beyond, float above) const
    {
        auto point = outwards() * (radius() + beyond);
        point.y = height() + above;
        return point;
    }

    float turns = 0.f;
};

float spiralTurns(int edge)
{
    return (float) edge / (float) edgesPerTurn;
}

// White bands that lean outwards, each over the dark windows above the last one.
Solid spiral()
{
    constexpr auto recess = SrgbColour {0x48, 0x49, 0x43};
    constexpr auto ledge = SrgbColour {0xac, 0xaa, 0x9d};
    constexpr auto insideTheBandBelow = bandTop - pitch - 0.05f;
    constexpr auto back = -1.5f;

    auto bands = Sweep {.section = {{insideTheBandBelow, back, plaster},
                                    {insideTheBandBelow, -0.47f, recess},
                                    {bandFoot, -0.38f, recess},
                                    {bandFoot, 0.f, shadow},
                                    {bandTop, bandLean, plaster},
                                    {bandTop, back, ledge}}};

    for (auto edge = numTurns * edgesPerTurn; edge >= 0; --edge)
    {
        auto point = SpiralPoint {spiralTurns(edge)};
        bands.path.add({.at = point.at(0.f, 0.f),
                        .upwards = {0.f, 1.f, 0.f},
                        .outwards = point.outwards()});
    }

    return {std::move(bands), plaster};
}

// From the last turn of the spiral up to the level parapet.
Solid wallOverTheSpiral()
{
    constexpr auto thickness = 0.2f;
    constexpr auto insideTheBand = 1.01f;

    auto wall = Sweep {.section = {{-insideTheBand, -thickness},
                                   {-insideTheBand, 0.f},
                                   {0.f, 0.f},
                                   {0.f, -thickness}}};

    for (auto edge = numTurns * edgesPerTurn; edge >= (numTurns - 1) * edgesPerTurn;
         --edge)
    {
        auto point = SpiralPoint {spiralTurns(edge)};
        auto outwards = point.outwards();
        auto top = outwards * parapetRadius;
        top.y = parapetTop;

        auto rising = top - point.at(bandLean, bandTop);
        auto height = eacp::Maths::length(rising);
        auto upwards = rising / height;
        auto lean = dot(upwards, outwards);

        wall.path.add({.at = top,
                       .upwards = upwards,
                       .outwards = outwards * upwards.y - Vec3 {0.f, lean, 0.f},
                       .scale = height});
    }

    return {std::move(wall), plaster};
}

Lathe drum(float radius, float bottom, float top, int sides)
{
    return {.profile = {{bottom, radius}, {top, radius}}, .sides = sides};
}

Lathe hoop(float inner, float outer, float bottom, float top, int sides)
{
    return {.profile = {{bottom, inner},
                        {bottom, outer},
                        {top, outer},
                        {top, inner},
                        {bottom, inner}},
            .sides = sides};
}

float domeHeight(float radius)
{
    auto share = radius / domeRadius;
    return domeTop - 3.88f * share * share;
}

void addDome(eacp::Vector<Solid>& solids)
{
    constexpr auto skylight = SrgbColour {0xcd, 0xdd, 0xe3};
    constexpr auto sides = 48;
    constexpr auto numRings = 9;
    constexpr auto numRibs = 12;
    constexpr auto halfRib = 0.095f;

    auto dome =
        Lathe {.profile = {{rotundaRoof - 0.4f, domeRadius}}, .sides = sides};
    auto rib = Sweep {.section = {{-halfRib, -halfRib},
                                  {-halfRib, halfRib},
                                  {halfRib, halfRib},
                                  {halfRib, -halfRib}}};

    for (auto ring = 0; ring <= numRings; ++ring)
    {
        auto share = 1.f - (float) ring / (float) numRings;
        auto radius = domeRadius * share;
        dome.profile.add({domeHeight(radius), radius});

        auto ribRadius = oculusRadius + (domeRadius - oculusRadius) * share;
        auto slope = 2.f * 3.88f * ribRadius / (domeRadius * domeRadius);
        rib.path.add({.at = {0.f, domeHeight(ribRadius), ribRadius},
                      .upwards = eacp::Maths::normalize(Vec3 {0.f, 1.f, slope}),
                      .outwards = {1.f, 0.f, 0.f}});
    }

    solids.add({std::move(dome), skylight});
    solids.add({.shape = std::move(rib), .colour = lead, .copies = numRibs});

    for (auto radius: {3.893f, 6.647f})
    {
        auto height = domeHeight(radius);
        solids.add({hoop(radius - 0.057f,
                         radius + 0.057f,
                         height - 0.1f,
                         height + 0.064f,
                         sides),
                    lead});
    }

    solids.add({hoop(9.29f, 9.5f, rotundaRoof - 0.2f, 25.55f, sides), cream});
    solids.add({drum(1.13f, 28.72f, 29.29f, 24), cream});
}

void addRoof(eacp::Vector<Solid>& solids)
{
    constexpr auto roofing = SrgbColour {0xb2, 0xb1, 0xa8};
    constexpr auto fin = SrgbColour {0xcc, 0xca, 0xbf};
    constexpr auto sides = 96;
    constexpr auto numFins = 12;

    solids.add({drum(18.85f, 24.9f, rotundaRoof, sides), roofing});
    solids.add({hoop(18.72f, 18.95f, 24.9f, parapetTop - 0.01f, sides), plaster});
    solids.add({.shape = box({0.f, 25.5f, 13.94f}, {0.16f, 0.23f, 8.62f}),
                .colour = fin,
                .copies = numFins,
                .firstTurn = std::numbers::pi_v<float> / 2.f});
}
} // namespace

SolidGroup rotunda()
{
    constexpr auto insideTheFirstBand = 3.88f;

    auto group = SolidGroup {.places = {{rotundaAxis}}};
    auto& solids = group.solids;

    solids.add(
        {drum(rotundaGroundRadius, foundation, insideTheFirstBand, 2 * edgesPerTurn),
         plaster});
    solids.add(spiral());
    solids.add(wallOverTheSpiral());
    addRoof(solids);
    addDome(solids);

    return group;
}

SolidGroup smallRotunda()
{
    constexpr auto sides = 48;
    constexpr auto numMullions = 26;
    constexpr auto roofEdge = SrgbColour {0x30, 0x31, 0x32};
    constexpr auto roofing = SrgbColour {0xbf, 0xc0, 0xb6};
    constexpr auto skylight = SrgbColour {0x69, 0x77, 0x7a};
    constexpr auto lantern = SrgbColour {0xe0, 0xdd, 0xd3};

    auto group = SolidGroup {.places = {{{-22.16f, 7.76f}}}};
    auto& solids = group.solids;

    solids.add({drum(6.25f, foundation, 4.14f, sides), plaster});
    solids.add({drum(7.46f, 3.91f, 9.13f, sides), plaster});
    solids.add({drum(6.92f, 9.f, 16.22f, sides), glass});
    solids.add({drum(7.76f, 16.17f, 17.23f, sides), roofEdge});
    solids.add({drum(7.47f, 17.1f, 17.28f, sides), roofing});
    solids.add({drum(5.07f, 17.2f, 17.37f, 12), skylight});
    solids.add({drum(1.65f, 17.3f, 18.44f, 12), lantern});
    solids.add({.shape = box({0.f, 17.5f, 2.52f}, {0.29f, 0.44f, 5.2f}),
                .colour = lead,
                .copies = 6,
                .firstTurn = std::numbers::pi_v<float> / 2.f});

    for (auto middle: {10.21f, 15.11f})
        solids.add({.shape = box({0.f, middle, 6.946f}, {0.111f, 2.23f, 0.14f}),
                    .colour = metal,
                    .copies = numMullions});

    return group;
}
} // namespace blendiny::Landmarks::Guggenheim
