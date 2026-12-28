#include "StPatrick.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks::StPatrick
{
namespace
{
// The plan, heights and colours are from districts/patrick.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto towerTop = 41.45f;

constexpr auto numSpireSides = 8;
constexpr auto spireSide = eacp::Maths::radians(360.f / (float) numSpireSides);
constexpr auto spireRadius = 5.18f;
constexpr auto spireFoot = 57.91f;
constexpr auto spireTop = 97.71f;
constexpr auto spireTopRadius = 0.28f;
constexpr auto crossFoot = 97.69f;
constexpr auto crossTop = 100.43f;

constexpr auto towardsStreet = eacp::Maths::radians(90.f);

void addAround(eacp::Vector<Solid>& solids, eacp::Vector<Solid> parts, int copies)
{
    for (auto& part: parts)
    {
        part.copies = copies;
        solids.add(std::move(part));
    }
}

// The three steps of the corner between two walls, under its pinnacle.
void addTowerCorner(eacp::Vector<Solid>& solids)
{
    constexpr auto middle = World::PointXZ {4.38f, 4.44f};

    auto addStep = [&](float width, float bottom, float top, Shapes::SrgbColour tone)
    { solids.add(Towers::blockBetween(middle, width, width, bottom, top, tone)); };

    addStep(2.18f, belowTheSidewalks, 18.26f, stone);
    addStep(2.45f, 18.11f, 18.47f, trim);
    addStep(1.84f, 18.4f, 30.4f, stone);
    addStep(2.08f, 30.2f, 30.56f, trim);
    addStep(1.29f, 30.5f, 41.3f, stone);
    addPinnacle(solids, {middle.x, 40.74f, middle.z}, 1.49f, 14.21f);
}

void addBelfryWall(eacp::Vector<Solid>& solids)
{
    constexpr auto beforeWall = halfTower + 0.35f;

    addWindow(solids, {0.f, 19.07f, 5.23f, 11.4f, halfTower, 0.2f, {}, 8});

    for (auto across: {-0.87f, 0.87f})
        solids.add(
            {.shape = box({across, 23.6f, halfTower + 0.2f}, {0.17f, 9.06f, 0.3f}),
             .colour = stone});

    for (auto side: {-1.f, 1.f})
        solids.add({.shape = Beam {{side * 3.38f, 27.25f, beforeWall},
                                   {0.f, 34.82f, beforeWall},
                                   0.3f},
                    .colour = trim});

    for (auto across: {-2.235f, -0.745f, 0.745f, 2.235f})
        addWindow(solids, {across, 33.18f, 1.115f, 6.32f, halfTower, 0.1f, {}, 4});
}

World::Ring spirePlan(float radius)
{
    auto ring = World::Ring {};

    for (auto corner = 0; corner < numSpireSides; ++corner)
    {
        auto turn = ((float) corner + 0.5f) * spireSide;
        ring.add({radius * std::sin(turn), radius * std::cos(turn)});
    }

    return Towers::wound(std::move(ring));
}

// From the axis to the middle of a side.
float spireWallAt(float height)
{
    auto share = std::max(0.f, (height - spireFoot) / (spireTop - spireFoot));
    return std::lerp(spireRadius, spireTopRadius, share)
           * std::cos(spireSide * 0.5f);
}

// The dark slits in a side of the spire.
void addRecesses(eacp::Vector<Solid>& solids)
{
    constexpr auto numRecesses = 4;
    constexpr auto recessHeight = 5.9f;
    constexpr auto beforeStone = 0.04f;

    for (auto index = 0; index < numRecesses; ++index)
    {
        auto foot = spireFoot + 2.66f + 7.41f * (float) index;
        auto top = foot + recessHeight;
        auto width = 0.2f * spireWallAt((foot + top) * 0.5f);
        auto inside = width * 0.5f - beforeStone;

        solids.add({.shape = Beam {{0.f, foot, spireWallAt(foot) - inside},
                                   {0.f, top, spireWallAt(top) - inside},
                                   width},
                    .colour = shade});
    }
}

void addSpireSide(eacp::Vector<Solid>& solids)
{
    auto wall = spireWallAt(spireFoot);
    auto topWall = spireWallAt(spireTop);
    auto cornerPerWall = std::tan(spireSide * 0.5f);
    auto corner = wall * cornerPerWall;

    addWindow(solids, {0.f, 43.24f, 2.66f, 11.9f, wall, 0.1f, {}, 6});
    solids.add({.shape = box({0.f, 48.4f, wall + 0.1f}, {0.167f, 10.3f, 0.25f}),
                .colour = stone});
    solids.add({.shape = box({corner, 49.75f, wall}, {0.49f, 16.88f, 0.51f}),
                .colour = trim});
    addPinnacle(solids, {corner, 54.87f, wall}, 0.65f, 8.54f);
    addGablet(solids, {0.f, 54.51f, 3.68f, 5.68f, wall, 0.3f});

    solids.add({.shape = Beam {{corner, spireFoot, wall},
                               {topWall * cornerPerWall, spireTop, topWall},
                               0.25f},
                .colour = trim});
    addRecesses(solids);
}

void addSpire(eacp::Vector<Solid>& solids)
{
    auto plan = spirePlan(spireRadius);

    addCourse(solids, plan, {towerTop - 0.3f, spireFoot, 0.f, stone});
    solids.add({.shape = Frustum {.bottom = spireFoot,
                                  .top = spireTop,
                                  .lower = plan,
                                  .upper = spirePlan(spireTopRadius)},
                .colour = stone});
    addCross(solids, {0.f, crossFoot, 0.f}, crossTop - crossFoot);

    for (auto bottom: {towerTop, 43.35f, 56.88f, 57.84f})
        addCourse(solids, plan, {bottom, bottom + 0.32f, 0.33f, trim});

    auto side = eacp::Vector<Solid> {};
    addSpireSide(side);
    addAround(solids, std::move(side), numSpireSides);
}
} // namespace

void addTowers(Landmark& landmark)
{
    constexpr auto middle = fifthAvenueWall - halfTower;
    constexpr auto width = 2.f * halfTower;
    constexpr auto proud = 0.36f;

    for (auto across: {-towerAcross, towerAcross})
        addWalls(landmark,
                 Towers::centredBlock({across, middle}, width, width),
                 0.f,
                 towerTop,
                 stone);

    auto towers =
        SolidGroup {.places = {{{-towerAcross, middle}}, {{towerAcross, middle}}}};
    auto plan = Towers::centredBlock({}, width, width);
    addPlinth(towers.solids, plan);
    addCourse(towers.solids, plan, {16.41f, 16.69f, proud, dove});
    addCourse(towers.solids, plan, {18.02f, 18.5f, proud, trim});
    addCourse(towers.solids, plan, {32.23f, 32.51f, proud, trim});
    addCourse(towers.solids, plan, {40.63f, 40.91f, proud, trim});
    addCourse(towers.solids, plan, {41.2f, towerTop + 0.15f, proud, trim});

    auto quarter = eacp::Vector<Solid> {};
    addTowerCorner(quarter);
    addBelfryWall(quarter);
    addAround(towers.solids, std::move(quarter), 4);
    addSpire(towers.solids);
    landmark.solidGroups.add(std::move(towers));

    auto streetSides =
        SolidGroup {.places = {{{-towerAcross, middle}, -towardsStreet},
                               {{towerAcross, middle}, towardsStreet}}};
    addWindow(streetSides.solids, {0.f, 4.36f, 4.02f, 8.21f, halfTower, 0.13f});
    addGablet(streetSides.solids, {0.f, 12.91f, 5.61f, 3.38f, halfTower, 0.3f});
    landmark.solidGroups.add(std::move(streetSides));
}
} // namespace blendiny::Landmarks::StPatrick
