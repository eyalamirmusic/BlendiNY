#include "HuntPedestal.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/liberty.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace HuntPedestal
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

constexpr auto weatheredStone = SrgbColour {0xb8, 0x9d, 0x80};
constexpr auto recess = SrgbColour {0x77, 0x64, 0x4e};
constexpr auto shadow = SrgbColour {0x59, 0x4c, 0x3c};
constexpr auto opening = SrgbColour {0x26, 0x29, 0x25};
constexpr auto bronze = SrgbColour {0x50, 0x85, 0x79};
constexpr auto darkBronze = SrgbColour {0x32, 0x5b, 0x50};
constexpr auto paleBronze = SrgbColour {0x72, 0xa3, 0x8b};

constexpr auto numSides = 4;
constexpr auto insideTheRoof = 0.01f;

struct Course
{
    float bottom = 0.f;
    float top = 0.f;
    float halfWidth = 0.f;
    SrgbColour colour;
};

constexpr auto courses = std::array {Course {8.6f, 12.f, 22.1f, paleStone},
                                     Course {12.f, 15.1f, 18.3f, paleStone},
                                     Course {15.1f, 18.16f, 14.7f, stone},
                                     Course {18.16f, 21.68f, 9.48f, stone},
                                     Course {21.68f, 24.35f, 9.13f, granite},
                                     Course {24.35f, 25.43f, 9.61f, stone},
                                     Course {25.43f, 26.32f, 9.2f, stone},
                                     Course {26.32f, 31.09f, 8.14f, stone},
                                     Course {31.09f, 38.97f, 7.44f, shadow},
                                     Course {38.97f, 39.58f, 8.28f, granite},
                                     Course {39.58f, 40.43f, 8.81f, stone},
                                     Course {40.43f, 41.21f, 9.07f, capStone}};

struct Moulding
{
    float middle = 0.f;
    float halfWidth = 0.f;
    float height = 0.f;
    SrgbColour colour;
};

constexpr auto mouldings =
    std::array {Moulding {17.96f, 14.92f, 0.29f, capStone},
                Moulding {20.33f, 9.52f, 0.14f, weatheredStone},
                Moulding {21.52f, 9.68f, 0.24f, capStone},
                Moulding {24.34f, 9.67f, 0.21f, capStone},
                Moulding {25.44f, 9.86f, 0.16f, capStone},
                Moulding {25.82f, 9.44f, 0.29f, weatheredStone},
                Moulding {26.31f, 8.71f, 0.63f, stone},
                Moulding {26.68f, 8.46f, 0.25f, capStone},
                Moulding {30.64f, 8.31f, 0.28f, weatheredStone},
                Moulding {31.12f, 8.38f, 0.31f, capStone},
                Moulding {39.09f, 8.42f, 0.27f, capStone},
                Moulding {39.61f, 8.57f, 0.24f, weatheredStone},
                Moulding {40.39f, 8.94f, 0.16f, shadow}};

// Square, with its corners cut off.
struct Block
{
    float bottom = 0.f;
    float top = 0.f;
    float halfWidth = 0.f;
    float cut = 0.f;
    SrgbColour colour;
};

constexpr auto upperBlocks =
    std::array {Block {41.2f, 45.f, 6.62f, 1.35f, stone},
                Block {45.f, 45.48f, 6.88f, 1.41f, capStone},
                Block {45.48f, 45.67f, 6.72f, 1.78f, darkBronze},
                Block {45.67f, 46.82f, 6.59f, 1.85f, bronze},
                Block {46.82f, top, 6.62f, 1.82f, paleBronze}};

struct Terrace
{
    float halfWidth = 0.f;
    float bottom = 0.f;
    float top = 0.f;
    int numSteps = 1;
};

constexpr auto terraces = std::array {Terrace {22.1f, foot, 12.f, 20},
                                      Terrace {18.3f, 12.f, 15.1f, 18},
                                      Terrace {14.7f, 15.1f, 18.16f, 18}};

World::Ring cutSquare(float halfWidth, float cut)
{
    auto side = halfWidth - cut;

    return Towers::wound({{-side, -halfWidth},
                          {side, -halfWidth},
                          {halfWidth, -side},
                          {halfWidth, side},
                          {side, halfWidth},
                          {-side, halfWidth},
                          {-halfWidth, side},
                          {-halfWidth, -side}});
}

// An upright plate whose upper and lower edges slope alike. Its middle line runs
// between two points, the first one on the left.
Slab slopingPlate(
    Slab::Corner left, Slab::Corner right, float height, float middle, float depth)
{
    auto half = height * 0.5f;

    return {.outline = {{left.across, left.height - half},
                        {right.across, right.height - half},
                        {right.across, right.height + half},
                        {left.across, left.height + half}},
            .back = middle - depth * 0.5f,
            .front = middle + depth * 0.5f};
}

Slab disc(const Vec3& backMiddle, float radius, float depth)
{
    constexpr auto numCorners = 12;
    auto plate = Slab {.back = backMiddle.z, .front = backMiddle.z + depth};

    for (auto corner = 0; corner < numCorners; ++corner)
    {
        auto turn = eacp::Maths::radians(360.f * (float) corner / numCorners);
        plate.outline.add({backMiddle.x + radius * std::cos(turn),
                           backMiddle.y + radius * std::sin(turn)});
    }

    return plate;
}

struct Mason
{
    template <typename Shape>
    void addOnEverySide(Shape shape, SrgbColour colour)
    {
        solids.add({std::move(shape), colour, numSides});
    }

    void addBox(const Vec3& middle, const Vec3& size, SrgbColour colour)
    {
        addOnEverySide(box(middle, size), colour);
    }

    // One on the left and one on the right.
    void addPair(Vec3 middle, const Vec3& size, SrgbColour colour)
    {
        addBox(middle, size, colour);
        middle.x = -middle.x;
        addBox(middle, size, colour);
    }

    void addCourses()
    {
        auto addSquare =
            [&](float bottom, float upper, float halfWidth, SrgbColour colour)
        {
            auto width = halfWidth * 2.f;
            solids.add(
                Towers::blockBetween({}, width, width, bottom, upper, colour));
        };

        for (auto& [bottom, upper, halfWidth, colour]: courses)
            addSquare(bottom, upper, halfWidth, colour);

        for (auto& [middle, halfWidth, height, colour]: mouldings)
            addSquare(
                middle - height * 0.5f, middle + height * 0.5f, halfWidth, colour);

        for (auto& [bottom, upper, halfWidth, cut, colour]: upperBlocks)
        {
            auto plan = cutSquare(halfWidth, cut);
            solids.add({Frustum {bottom, upper, plan, plan}, colour});
        }
    }

    // Two flights that climb from both sides to a landing in the middle.
    void addTerraceStairs(const Terrace& terrace)
    {
        constexpr auto halfLanding = 2.88f;
        constexpr auto run = 6.29f;
        constexpr auto width = 2.285f;

        auto [wall, bottom, upper, numSteps] = terrace;
        auto rise = upper - bottom;
        auto outside = wall + width;
        auto middle = wall + width * 0.5f;

        addBox({0.f, bottom + rise * 0.5f, middle},
               {2.f * halfLanding, rise, width},
               paleStone);
        addBox({0.f, upper - 0.059f, middle},
               {2.f * halfLanding + 0.007f, 0.137f, width + 0.003f},
               capStone);
        addBox({0.f, upper + 0.372f, outside},
               {2.f * halfLanding, 0.86f, 0.28f},
               paleStone);
        addBox({0.f, upper + 0.852f, outside},
               {2.f * halfLanding + 0.071f, 0.146f, 0.379f},
               capStone);

        auto parapet = wall - halfLanding;
        auto parapetMiddle = halfLanding + parapet * 0.5f;
        addPair({parapetMiddle, upper + 0.41f, wall - 0.174f},
                {parapet, 0.82f, 0.308f},
                paleStone);
        addPair({parapetMiddle, upper + 0.874f, wall - 0.172f},
                {parapet + 0.026f, 0.134f, 0.423f},
                capStone);

        auto steepness = std::hypot(run, rise) / run;

        auto addBanister = [&](float above, float height, float depth, auto colour)
        {
            auto high = upper + above;
            auto low = bottom + above;
            auto far = halfLanding + run;
            height *= steepness;

            addOnEverySide(
                slopingPlate(
                    {halfLanding, high}, {far, low}, height, outside, depth),
                colour);
            addOnEverySide(
                slopingPlate(
                    {-far, low}, {-halfLanding, high}, height, outside, depth),
                colour);
        };

        addBanister(0.304f, 1.078f, 0.282f, paleStone);
        addBanister(0.854f, 0.142f, 0.377f, capStone);

        for (auto side: {-1.f, 1.f})
            for (auto& step:
                 stepsOf({.start = {side * (halfLanding + run), bottom, middle},
                          .uphill = {-side, 0.f, 0.f},
                          .length = run,
                          .rise = rise,
                          .width = width,
                          .numSteps = numSteps,
                          .depth = insideTheRoof}))
                addOnEverySide(step, paleStone);
    }

    void addDoor()
    {
        constexpr auto apex = 21.495f;
        constexpr auto eaves = 20.864f;
        constexpr auto halfGable = 1.88f;

        addBox({0.f, 19.55f, 9.52f}, {2.61f, 2.76f, 0.12f}, opening);
        addPair({1.49f, 19.56f, 9.65f}, {0.37f, 2.8f, 0.32f}, capStone);
        addBox({0.f, 20.946f, 9.653f}, {2.612f, 0.244f, 0.28f}, weatheredStone);
        addBox({0.f, 21.077f, 9.626f}, {1.513f, 0.432f, 0.215f}, stone);
        addOnEverySide(
            slopingPlate({-halfGable, eaves}, {0.f, apex}, 0.4f, 9.63f, 0.35f),
            capStone);
        addOnEverySide(
            slopingPlate({0.f, apex}, {halfGable, eaves}, 0.4f, 9.63f, 0.35f),
            capStone);
    }

    void addShields()
    {
        constexpr auto numPerSide = 10;
        constexpr auto spacing = 1.82f;

        for (auto index = 0; index < numPerSide; ++index)
        {
            auto x = ((float) index - (numPerSide - 1) * 0.5f) * spacing;
            addOnEverySide(disc({x, 23.022f, 9.098f}, 0.795f, 0.166f), granite);
            addOnEverySide(disc({x, 23.022f, 9.098f}, 0.637f, 0.293f),
                           weatheredStone);
            addBox({x, 25.97f, 9.09f}, {0.79f, 0.48f, 0.58f}, stone);
        }
    }

    void addLoggia()
    {
        constexpr auto middle = 35.f;
        constexpr auto pitch = 2.81f;

        addPair({6.22f, middle, 7.72f}, {3.98f, 7.85f, 0.97f}, stone);

        for (auto bay: {-1.f, 0.f, 1.f})
        {
            auto x = bay * pitch;
            addBox({x, middle, 7.48f}, {2.45f, 6.83f, 0.11f}, recess);
            addBox({x, 38.156f, 7.787f}, {2.452f, 0.227f, 0.711f}, granite);
        }

        addBox({0.f, 33.236f, 7.5f}, {0.959f, 1.923f, 0.12f}, opening);
        addBox({0.f, 34.308f, 7.577f}, {1.331f, 0.187f, 0.254f}, granite);

        for (auto column: {-1.5f, -0.5f, 0.5f, 1.5f})
        {
            auto x = column * pitch;
            addBox({x, middle, 7.97f}, {0.91f, 7.29f, 0.98f}, stone);

            for (auto [height, width, thickness]: {Vec3 {31.48f, 1.37f, 0.48f},
                                                   Vec3 {31.79f, 1.14f, 0.15f},
                                                   Vec3 {38.32f, 1.2f, 0.24f},
                                                   Vec3 {38.62f, 1.34f, 0.4f},
                                                   Vec3 {38.89f, 1.51f, 0.17f}})
                addBox({x, height, 7.985f}, {width, thickness, 1.21f}, capStone);
        }

        addBox({0.f, 31.83f, 8.02f}, {9.7f, 1.f, 0.36f}, stone);
    }

    void addBalcony()
    {
        constexpr auto postSpacing = 2.18f;

        addBox({0.f, 41.71f, 8.91f}, {18.f, 0.98f, 0.32f}, stone);
        addBox({0.f, 42.28f, 8.92f}, {18.19f, 0.17f, 0.49f}, capStone);

        for (auto post = -4; post <= 4; ++post)
        {
            auto x = (float) post * postSpacing;
            addBox({x, 41.85f, 8.91f}, {0.48f, 1.33f, 0.58f}, stone);
            addBox({x, 42.56f, 8.91f}, {0.65f, 0.17f, 0.73f}, capStone);
        }

        addBox({0.f, 42.75f, 6.679f}, {1.32f, 1.36f, 0.18f}, opening);
        addBox({0.f, 43.528f, 6.751f}, {1.775f, 0.181f, 0.358f}, stone);
        addBox({0.f, 44.469f, 6.6f}, {10.2f, 0.172f, 0.321f}, granite);
    }

    eacp::Vector<Solid> solids;
};

eacp::Vector<Slab> stepsOf(const Flight& flight)
{
    auto& [start, uphill, length, rise, width, numSteps, depth] = flight;
    auto going = length / (float) numSteps;
    auto steps = eacp::Vector<Slab> {};

    for (auto step = 0; step < numSteps; ++step)
    {
        auto climb = rise * (float) (step + 1) / (float) (numSteps + 1);
        auto middle = start + uphill * (going * ((float) step + 0.5f));
        middle.y += (climb - depth) * 0.5f;

        steps.add(box(middle,
                      {std::abs(uphill.x) * going + std::abs(uphill.z) * width,
                       climb + depth,
                       std::abs(uphill.z) * going + std::abs(uphill.x) * width}));
    }

    return steps;
}
} // namespace HuntPedestal

eacp::Vector<Solid> huntPedestal()
{
    auto mason = HuntPedestal::Mason {};
    mason.addCourses();

    for (auto& terrace: HuntPedestal::terraces)
        mason.addTerraceStairs(terrace);

    mason.addDoor();
    mason.addShields();
    mason.addLoggia();
    mason.addBalcony();

    return std::move(mason.solids);
}
} // namespace blendiny::Landmarks
