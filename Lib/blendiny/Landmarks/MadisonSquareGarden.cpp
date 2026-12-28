#include "LandmarkEntries.h"
#include "MadisonSquareGardenWings.h"
#include "PennSite.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/penn.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace Garden
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

// The average of the original's pattern of slats.
constexpr auto brownConcrete = SrgbColour {0x81, 0x5b, 0x43};
constexpr auto slatShade = SrgbColour {0x69, 0x4b, 0x32};
constexpr auto recessBrown = SrgbColour {0x43, 0x39, 0x34};
constexpr auto plinthGrey = SrgbColour {0x55, 0x4f, 0x49};
constexpr auto iron = SrgbColour {0x36, 0x36, 0x38};
constexpr auto steel = SrgbColour {0x92, 0x98, 0x9f};
constexpr auto silver = SrgbColour {0xc1, 0xc4, 0xc5};
constexpr auto white = SrgbColour {0xed, 0xec, 0xe8};
constexpr auto roofing = SrgbColour {0x95, 0x8e, 0x87};
constexpr auto cableGrey = SrgbColour {0x82, 0x7c, 0x76};
constexpr auto stairGlass = SrgbColour {0x33, 0x41, 0x54};
constexpr auto canopyNavy = SrgbColour {0x0f, 0x38, 0x61};
constexpr auto screenFrame = SrgbColour {0x19, 0x1e, 0x24};
constexpr auto darkScreen = SrgbColour {0x2b, 0x35, 0x41};

constexpr auto axis = PointXZ {-2.803f, -0.378f};

constexpr auto numBays = 48;
constexpr auto bay = eacp::Maths::twoPi / (float) numBays;
constexpr auto halfBay = bay * 0.5f;

// Below the pavement, which is level here.
constexpr auto foot = -0.6f;

constexpr auto drumRadius = 63.74f;
constexpr auto panelMiddle = 64.355f;
constexpr auto panelFront = panelMiddle + 0.1115f;
constexpr auto panelTop = 42.256f;
constexpr auto ringRadius = 64.92f;
constexpr auto ringBottom = 44.46f;
constexpr auto ringTop = 45.72f;
constexpr auto insideRing = ringBottom + 0.1f;
constexpr auto roofRadius = 61.57f;

Vec3 pointAt(float turn, const Vec3& local)
{
    auto [x, z] = Frame {{}, turn}.toWorld({local.x, local.z});
    return {x, local.y, z};
}

// A box from one height to another, repeated around the drum.
Solid around(float turn,
             int copies,
             SrgbColour colour,
             const Vec3& size,
             float bottom,
             float radius)
{
    auto middle = Vec3 {0.f, bottom + size.y * 0.5f, radius};

    return {.shape = box(middle, size),
            .colour = colour,
            .copies = copies,
            .firstTurn = turn};
}

Solid hoop(SrgbColour colour, float inner, float outer, float bottom, float top)
{
    return {.shape = Lathe {.profile = {{bottom, inner},
                                        {bottom, outer},
                                        {top, outer},
                                        {top, inner},
                                        {bottom, inner}},
                            .sides = numBays},
            .colour = colour,
            .firstTurn = halfBay};
}

// The cables hang from the ring, so the roof is lowest in the middle.
float roofHeightAt(float radius)
{
    constexpr auto lowest = 38.69f;
    constexpr auto sag = 6.27f;
    auto share = radius / roofRadius;

    return lowest + sag * share * share;
}

Solid saggingRoof()
{
    constexpr auto underside = 38.f;
    constexpr auto numSteps = 8;
    constexpr auto innerRadius = 8.f;

    auto roof = Lathe {.profile = {{underside, roofRadius}}, .sides = numBays};

    for (auto step = 0; step < numSteps; ++step)
    {
        auto radius =
            std::lerp(roofRadius, innerRadius, (float) step / (float) numSteps);
        roof.profile.add({roofHeightAt(radius), radius});
    }

    roof.profile.add({roofHeightAt(innerRadius), innerRadius});

    return {.shape = std::move(roof), .colour = roofing, .firstTurn = halfBay};
}

void addDrum(eacp::Vector<Solid>& solids)
{
    constexpr auto thickness = 1.5f;
    constexpr auto ribRadius = 64.52f;

    auto wholeDrum = [&](SrgbColour colour, Vec3 size, float bottom, float radius)
    { solids.add(around(0.f, numBays, colour, size, bottom, radius)); };

    auto joints = [&](SrgbColour colour, Vec3 size, float bottom, float radius)
    { solids.add(around(halfBay, numBays, colour, size, bottom, radius)); };

    solids.add(
        hoop(recessBrown, drumRadius - thickness, drumRadius, foot, insideRing));
    solids.add(hoop(white, roofRadius - 0.02f, ringRadius, ringBottom, ringTop));

    wholeDrum(brownConcrete, {8.476f, panelTop - foot, 0.223f}, foot, panelMiddle);
    wholeDrum(plinthGrey, {7.595f, 2.155f - foot, 0.239f}, foot, 64.486f);

    // Closes the gap between the panels and the drum.
    wholeDrum(brownConcrete, {8.5f, 0.18f, 1.f}, panelTop - 0.12f, 64.06f);

    joints(iron, {1.002f, insideRing - foot, 0.6f}, foot, ribRadius);
    joints(stairGlass, {0.81f, 38.81f, 0.1f}, 0.655f, 64.81f);
    joints(silver, {0.782f, 1.44f, 0.2f}, 42.685f, 64.8f);
}

void addDrumBars(eacp::Vector<ThinBar>& bars)
{
    constexpr auto slatSpacing = 1.313f;
    constexpr auto slatThickness = 0.05f;
    constexpr auto strutThickness = 0.083f;
    constexpr auto onlyNearby = 0.f;

    for (auto index = 0; index < numBays; ++index)
    {
        auto turn = bay * (float) index;
        auto outwards = pointAt(turn, {0.f, 0.f, 1.f});

        auto add =
            [&](const Vec3& from, const Vec3& to, float thickness, SrgbColour colour)
        {
            bars.add({.from = pointAt(turn, from),
                      .to = pointAt(turn, to),
                      .thickness = thickness,
                      .farThickness = onlyNearby,
                      .colour = colour,
                      .facing = outwards});
        };

        for (auto slat = -2; slat <= 2; ++slat)
        {
            auto across = slatSpacing * (float) slat;
            add({across, foot, panelFront + 0.02f},
                {across, panelTop - 0.06f, panelFront + 0.02f},
                slatThickness,
                slatShade);
        }

        for (auto side: {-1.f, 1.f})
            add({3.499f * side, panelTop, panelMiddle},
                {0.076f * side, insideRing, panelMiddle},
                strutThickness,
                iron);
    }
}

void addRoofCables(eacp::Vector<ThinBar>& bars)
{
    constexpr auto aboveRoof = 0.03f;
    constexpr auto radii = std::array {46.f, 54.f, roofRadius + 0.5f};

    for (auto index = 0; index < numBays; ++index)
    {
        auto turn = halfBay + bay * (float) index;
        auto last = Vec3 {0.f, roofHeightAt(38.f) - aboveRoof, 38.f};

        for (auto radius: radii)
        {
            auto next = Vec3 {0.f, roofHeightAt(radius) + aboveRoof, radius};
            bars.add({.from = pointAt(turn, last),
                      .to = pointAt(turn, next),
                      .thickness = 0.14f,
                      .colour = cableGrey});
            last = next;
        }
    }
}

void addRoof(eacp::Vector<Solid>& solids)
{
    solids.add(saggingRoof());

    solids.add(
        {.shape = Lathe {.profile = {{38.48f, 8.08f}, {39.34f, 8.08f}}, .sides = 36},
         .colour = steel});
    solids.add(
        {.shape = Lathe {.profile = {{39.2f, 6.73f}, {39.411f, 6.73f}}, .sides = 32},
         .colour = iron});
    solids.add({.shape = box({0.f, 39.591f, 0.f}, {5.25f, 0.531f, 11.31f}),
                .colour = steel});
    solids.add({.shape = box({0.f, 39.956f, 0.f}, {5.32f, 0.269f, 11.42f}),
                .colour = white});

    auto addUnits = [&](int firstCable,
                        int copies,
                        SrgbColour colour,
                        const Vec3& size,
                        float radius)
    {
        // Into the slope of the roof.
        constexpr auto sunk = 0.3f;
        auto turn = halfBay + bay * (float) firstCable;
        auto whole = Vec3 {size.x, size.y + sunk, size.z};
        solids.add(around(
            turn, copies, colour, whole, roofHeightAt(radius) - sunk, radius));
    };

    addUnits(3, 12, steel, {3.327f, 1.592f, 3.124f}, 56.f);
    addUnits(3, 12, silver, {1.091f, 0.482f, 3.44f}, 53.f);
    addUnits(2, 6, screenFrame, {3.08f, 0.404f, 2.866f}, 22.f);
    addUnits(2, 8, steel, {1.81f, 0.53f, 2.29f}, 26.8f);

    solids.add(
        around(halfBay, numBays, steel, {0.796f, 0.23f, 2.29f}, 45.648f, 63.25f));
}

// The four glazed stair towers, on the diagonals.
struct CornerTower
{
    static constexpr auto width = 17.385f;
    static constexpr auto depth = 11.446f;
    static constexpr auto top = 42.674f;
    static constexpr auto front = 72.73f;
    static constexpr auto middle = front - depth * 0.5f;
    static constexpr auto copies = 4;
    static constexpr auto firstTurn = eacp::Maths::halfPi * 0.5f;

    static World::Ring outlineOf(int copy)
    {
        auto turn = firstTurn + eacp::Maths::halfPi * (float) copy;
        auto outline = World::Ring {};

        for (auto corner: Towers::centredBlock({0.f, middle}, width, depth))
            outline.add(Frame {axis, turn}.toWorld(corner));

        return outline;
    }

    static Solid
        part(SrgbColour colour, const Vec3& size, float bottom, float radius)
    {
        return around(firstTurn, copies, colour, size, bottom, radius);
    }

    static void addSolids(eacp::Vector<Solid>& solids)
    {
        constexpr auto screenBottom = 14.274f - 11.819f * 0.5f;

        solids.add(part(steel, {17.73f, 0.263f, 11.867f}, 42.67f, front - 5.671f));
        solids.add(part(steel, {8.1f, 1.502f, 4.09f}, 42.933f, 67.166f));
        solids.add(part(screenFrame,
                        {13.97f, 12.239f, 0.515f},
                        screenBottom - 0.21f,
                        front + 0.1575f));
        solids.add(
            part(darkScreen, {13.54f, 11.819f, 0.1f}, screenBottom, front + 0.4f));
        solids.add(
            part(canopyNavy, {18.117f, 0.664f, 3.801f}, 4.291f, front + 1.176f));
    }
};

eacp::Vector<Tier> cornerTowers()
{
    auto stack =
        Towers::Stack {.look = Towers::glassWalls(3), .storeys = {3.794f, 4.623f}};

    for (auto copy = 0; copy < CornerTower::copies; ++copy)
        stack.add(CornerTower::outlineOf(copy), 0.f, CornerTower::top);

    return std::move(stack.tiers);
}

eacp::Vector<World::Ring> walls()
{
    auto drum = World::Ring {};

    for (auto index = 0; index < numBays; ++index)
        drum.add(
            Frame {axis, halfBay + bay * (float) index}.toWorld({0.f, ringRadius}));

    auto rings = eacp::Vector<World::Ring> {std::move(drum)};

    for (auto copy = 0; copy < CornerTower::copies; ++copy)
        rings.add(CornerTower::outlineOf(copy));

    return rings;
}
} // namespace
} // namespace Garden

Landmark madisonSquareGarden()
{
    auto landmark = Landmark {};
    landmark.name = "Madison Square Garden";
    landmark.bins = {1082908};
    landmark.frame = pennSite;
    landmark.tiers = Garden::cornerTowers();
    landmark.solidsAxis = Garden::axis;
    landmark.streetWalls = Garden::walls();

    Garden::addDrum(landmark.solids);
    Garden::addRoof(landmark.solids);
    Garden::CornerTower::addSolids(landmark.solids);
    Garden::addDrumBars(landmark.thinBars);
    Garden::addRoofCables(landmark.thinBars);

    auto wings = gardenWings();
    landmark.tiers.addFrom(wings.tiers);
    landmark.solidGroups = std::move(wings.solidGroups);
    landmark.streetWalls.addFrom(wings.streetWalls);

    return landmark;
}
} // namespace blendiny::Landmarks
