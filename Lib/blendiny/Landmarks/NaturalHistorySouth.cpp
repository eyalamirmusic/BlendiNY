#include "NaturalHistory.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pavilions'
// windows and courses are ours: the original leaves them blank.
constexpr auto windowFrame = Shapes::SrgbColour {0xac, 0x7d, 0x66};
constexpr auto pavilionAcross = 89.54f;
constexpr auto pavilionWidth = 23.02f;

struct WindowRow
{
    float middle = 0.f;
    float height = 0.f;
    bool hasArch = false;
};

constexpr auto windowRows = std::array {WindowRow {7.21f, 3.764f, false},
                                        WindowRow {13.13f, 3.764f, false},
                                        WindowRow {19.78f, 3.764f, true},
                                        WindowRow {26.028f, 2.91f, false}};

void addWindowColumn(eacp::Vector<Solid>& solids, float across, float wall)
{
    for (auto [middle, height, hasArch]: windowRows)
        addWindow(solids,
                  {{across, middle, wall}, 2.15f, height, hasArch, windowFrame});
}

void addCourses(eacp::Vector<Solid>& solids, float across, float width, float wall)
{
    struct Course
    {
        float middle = 0.f;
        float height = 0.f;
        float depth = 0.f;
        Shapes::SrgbColour colour {};
    };

    for (auto [middle, height, depth, colour]:
         {Course {4.81f, 0.41f, 0.22f, redStone},
          Course {10.13f, 0.38f, 0.42f, sandstone},
          Course {16.51f, 0.37f, 0.33f, granite},
          Course {23.56f, 0.315f, 0.29f, stone},
          Course {28.71f, 0.799f, 0.67f, sandstone}})
        addBox(solids,
               {across, middle, wall + depth * 0.37f},
               {width, height, depth},
               colour);
}

void addMiddleBlock(Landmark& landmark)
{
    addWalls(landmark, {{-64.503f, southAxis}, 39.43f, 43.35f}, 32.091f, sandstone);
    addWalls(landmark, {{-66.1f, southAxis}, 43.441f, 15.52f}, 14.473f, sandstone);
    addRoof(landmark,
            {.plan = {{-65.1f, southAxis}, 38.76f, 43.473f},
             .foot = 31.97f,
             .rise = 8.97f,
             .topShare = 0.432f,
             .colour = redTiles});
}

void addRanges(Landmark& landmark)
{
    constexpr auto range = 49.835f;
    constexpr auto numColumns = 13;

    addWalls(landmark, {{-61.19f, southAxis}, 33.1f, 148.1f}, 29.083f, sandstone);

    auto front = SolidGroup {};
    front.places.add({{-77.77f, southAxis}, eacp::Maths::radians(-90.f)});

    for (auto side: {-1.f, 1.f})
    {
        addRoof(landmark,
                {.plan = {{-61.37f, southAxis + side * 49.64f}, 33.75f, 53.4f},
                 .foot = 28.99f,
                 .rise = 7.21f,
                 .topShare = 0.728f,
                 .colour = redTiles});
        addCourses(front.solids, side * range, 49.42f, 0.f);

        for (auto column = 0; column < numColumns; ++column)
            addWindowColumn(
                front.solids, side * (27.08f + 3.792f * (float) column), 0.04f);
    }

    landmark.solidGroups.add(std::move(front));
}

void addPavilions(Landmark& landmark)
{
    constexpr auto middleX = -67.9f;
    constexpr auto depth = 27.24f;
    constexpr auto columnSpacing = 3.792f;

    // Clear of the turret at the corner.
    constexpr auto freeFront = 16.8f;
    constexpr auto freeEnd = 21.f;

    auto front = SolidGroup {};
    front.places.add(
        {{middleX - depth * 0.5f, southAxis}, eacp::Maths::radians(-90.f)});

    for (auto side: {-1.f, 1.f})
    {
        auto across = side * pavilionAcross;
        auto z = southAxis + across;

        addWalls(landmark, {{middleX, z}, depth, pavilionWidth}, 31.08f, sandstone);
        addWalls(landmark,
                 {{-66.11f, southAxis + side * 76.57f}, 23.03f, 5.29f},
                 30.54f,
                 sandstone);
        addRoof(landmark,
                {.plan = {{-68.328f, z}, 27.912f, 23.635f},
                 .foot = 31.01f,
                 .rise = 6.79f,
                 .topShare = 0.56f,
                 .colour = redTiles});

        auto freeMiddle =
            side * (pavilionAcross - (pavilionWidth - freeFront) * 0.5f);
        addCourses(front.solids, freeMiddle, freeFront, 0.f);

        for (auto column = 0; column < 4; ++column)
            addWindowColumn(front.solids,
                            freeMiddle + columnSpacing * ((float) column - 1.5f),
                            0.04f);

        auto end = SolidGroup {};
        end.places.add({{middleX + depth * 0.5f - freeEnd * 0.5f,
                         z + side * pavilionWidth * 0.5f},
                        side > 0.f ? 0.f : std::numbers::pi_v<float>});
        addCourses(end.solids, 0.f, freeEnd, 0.f);

        for (auto column = -2; column <= 2; ++column)
            addWindowColumn(end.solids, columnSpacing * (float) column, 0.04f);

        landmark.solidGroups.add(std::move(end));
    }

    landmark.solidGroups.add(std::move(front));
}

struct Turret
{
    World::PointXZ centre {};
    float radius = 0.f;
    float eaves = 0.f;
    float roofRise = 0.f;
};

Solid drum(
    float radius, float bottom, float top, int sides, Shapes::SrgbColour colour)
{
    return {.shape =
                Lathe {.profile = {{bottom, radius}, {top, radius}}, .sides = sides},
            .colour = colour};
}

void addTurretWindows(eacp::Vector<Solid>& solids, const Turret& turret)
{
    static constexpr auto turnBetween = 0.396f;

    auto eaves = turret.eaves;
    auto width = turret.radius * 0.25f;

    for (auto column = -4; column <= 4; ++column)
    {
        auto addTurned = [&](float middle,
                             const World::PointXZ& size,
                             float proud,
                             Shapes::SrgbColour colour)
        {
            solids.add({.shape = box({0.f, middle, turret.radius},
                                     {size.x, size.z, 2.f * proud}),
                        .colour = colour,
                        .copies = 1,
                        .firstTurn = eacp::Maths::radians(-90.f)
                                     + turnBetween * (float) column});
        };

        auto addTurretWindow = [&](float middle, float height)
        {
            addTurned(middle, {width, height}, 0.08f, glass);
            addTurned(middle - height * 0.5f - 0.077f,
                      {width + 0.396f, 0.155f},
                      0.27f,
                      redStone);
        };

        for (auto middle: {7.63f, 13.52f, 19.657f, 25.04f})
            addTurretWindow(middle, 2.89f);

        addTurretWindow(eaves - 2.273f, 1.91f);
    }
}

void addTurret(Landmark& landmark, const Turret& turret)
{
    static constexpr auto numSides = 24;
    static constexpr auto halfCourse = 0.173f;

    auto [centre, radius, eaves, roofRise] = turret;
    auto tip = eaves + roofRise;

    auto group = SolidGroup {};
    group.places.add({centre, 0.f});

    auto& solids = group.solids;
    solids.add(drum(radius, belowTheGround, eaves, numSides, sandstone));
    solids.add({.shape = Lathe {.profile = {{eaves, radius + 0.2f}, {tip, 0.f}},
                                .sides = numSides},
                .colour = redTiles});
    solids.add(drum(0.093f, tip - 0.33f, tip + 1.283f, 6, bronze));

    auto addCourse = [&](float middle, Shapes::SrgbColour colour)
    {
        solids.add(drum(radius + 0.14f,
                        middle - halfCourse,
                        middle + halfCourse,
                        numSides,
                        colour));
    };

    for (auto middle: {4.95f, 10.441f, 16.84f, 22.82f, 27.06f})
        addCourse(middle, sandstone);

    addCourse(eaves - 0.385f, stone);
    addTurretWindows(solids, turret);
    landmark.solidGroups.add(std::move(group));

    auto& walls = landmark.streetWalls.create();

    for (auto side = 0; side < numSides; ++side)
    {
        auto turn = eacp::Maths::radians(360.f * (float) side / (float) numSides);
        walls.add({centre.x + radius * std::sin(turn),
                   centre.z + radius * std::cos(turn)});
    }
}

// Closes the slit between an inner turret and the range beside it.
void addTurretBack(Landmark& landmark, float side)
{
    addWalls(landmark,
             {{-80.8f, southAxis + side * 23.5f}, 6.4f, 4.4f},
             31.2f,
             sandstone);
}
} // namespace

void addSouthFront(Landmark& landmark)
{
    addMiddleBlock(landmark);
    addRanges(landmark);
    addPavilions(landmark);

    for (auto side: {-1.f, 1.f})
    {
        addTurret(landmark,
                  {{-83.19f, southAxis + side * 101.47f}, 6.383f, 33.35f, 9.f});
        addTurret(landmark,
                  {{-84.019f, southAxis + side * 21.3f}, 4.815f, 31.35f, 6.8f});
        addTurretBack(landmark, side);
    }
}
} // namespace blendiny::Landmarks::NaturalHistory
