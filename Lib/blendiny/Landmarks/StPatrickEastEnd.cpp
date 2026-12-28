#include "StPatrick.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

namespace blendiny::Landmarks::StPatrick
{
namespace
{
// The plan, heights and colours are from districts/patrick.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto numApseFaces = 5;
constexpr auto apseStep = eacp::Maths::radians(180.f / (float) numApseFaces);
constexpr auto towardsMadison = eacp::Maths::radians(180.f);

// Half of a ten-sided tower under half of a pointed roof. Its flat back is towards
// Fifth Avenue, inside the walls it closes.
struct Apse
{
    World::Ring plan() const { return halfDecagon(radius); }

    World::Ring halfDecagon(float outTo) const
    {
        auto ring = World::Ring {};

        for (auto corner = 0; corner <= numApseFaces; ++corner)
        {
            auto turn = turnOfCorner(corner);
            ring.add({outTo * std::sin(turn), middle + outTo * std::cos(turn)});
        }

        return Towers::wound(std::move(ring));
    }

    static float turnOfCorner(int corner)
    {
        return towardsMadison
               + apseStep * ((float) corner - 0.5f * (float) numApseFaces);
    }

    float faceWall() const { return radius * std::cos(apseStep * 0.5f); }
    float faceWidth() const { return 2.f * radius * std::sin(apseStep * 0.5f); }

    float middle = 0.f;
    float radius = 0.f;
    float roofRadius = 0.f;
    float bottom = 0.f;
    float eaves = 0.f;
    float rise = 0.f;
    Shapes::SrgbColour roof {};

    float windowFoot = 0.f;
    float windowHeight = 0.f;

    // Whether something else stands against the face in the middle.
    bool isMiddleHidden = false;
};

constexpr auto sanctuary = Apse {.middle = apseMiddle,
                                 .radius = halfNave,
                                 .roofRadius = halfRoof,
                                 .bottom = 15.f,
                                 .eaves = naveEaves,
                                 .rise = roofRise,
                                 .roof = slate,
                                 .windowFoot = 22.68f,
                                 .windowHeight = 7.94f};

constexpr auto ambulatory = Apse {.middle = -36.17f,
                                  .radius = 10.85f,
                                  .roofRadius = 10.95f,
                                  .eaves = aisleTop,
                                  .rise = 3.74f,
                                  .roof = copper,
                                  .windowFoot = 6.2f,
                                  .windowHeight = 7.94f,
                                  .isMiddleHidden = true};

constexpr auto halfChapel = 5.22f;
constexpr auto halfChapelRoof = 5.31f;
constexpr auto chapelEaves = 18.04f;
constexpr auto chapelRise = 5.53f;
constexpr auto chapelWest = -36.44f;

constexpr auto chapelApse = Apse {.middle = -53.47f,
                                  .radius = halfChapel,
                                  .roofRadius = halfChapelRoof,
                                  .eaves = chapelEaves,
                                  .rise = chapelRise,
                                  .roof = copper,
                                  .windowFoot = 6.14f,
                                  .windowHeight = 10.37f};

Solid pointedRoof(const Apse& apse)
{
    auto lower = apse.halfDecagon(apse.roofRadius);
    auto upper = World::Ring {};

    for (auto corner = 0; corner < lower.size(); ++corner)
        upper.add({0.f, apse.middle});

    return {.shape = Frustum {.bottom = apse.eaves,
                              .top = apse.eaves + apse.rise,
                              .lower = lower,
                              .upper = upper},
            .colour = apse.roof};
}

SolidGroup facesOf(const Apse& apse)
{
    auto group = SolidGroup {};

    for (auto face = 0; face < numApseFaces; ++face)
        if (!apse.isMiddleHidden || face != numApseFaces / 2)
            group.places.add(
                {{0.f, apse.middle}, apse.turnOfCorner(face) + apseStep * 0.5f});

    auto wall = apse.faceWall();
    auto width = apse.faceWidth();
    addWindow(group.solids,
              {0.f, apse.windowFoot, width * 0.77f, apse.windowHeight, wall});
    addGablet(group.solids,
              {0.f, apse.eaves - 0.22f, width * 0.87f, 2.87f, wall, 0.35f});

    return group;
}

SolidGroup pinnaclesOf(const Apse& apse)
{
    auto group = SolidGroup {};

    for (auto corner = 0; corner <= numApseFaces; ++corner)
        group.places.add({{0.f, apse.middle}, apse.turnOfCorner(corner)});

    addPinnacle(group.solids, {0.f, apse.eaves - 0.73f, apse.radius}, 0.693f, 5.22f);

    return group;
}

SolidGroup hipsOf(const Apse& apse)
{
    auto group = SolidGroup {};

    for (auto corner = 1; corner < numApseFaces; ++corner)
        group.places.add({{0.f, apse.middle}, apse.turnOfCorner(corner)});

    group.solids.add({.shape = Beam {{0.f, apse.eaves, apse.roofRadius},
                                     {0.f, apse.eaves + apse.rise, 0.f},
                                     0.17f},
                      .colour = stone});

    return group;
}

void addApse(Landmark& landmark, const Apse& apse)
{
    auto plan = apse.plan();
    auto& solids = landmark.solids;

    addWalls(landmark, plan, apse.bottom, apse.eaves, apse.roof);
    addCourse(solids, plan, {apse.eaves - 0.76f, apse.eaves - 0.52f, 0.28f, trim});
    solids.add(pointedRoof(apse));

    if (apse.bottom == 0.f)
        addPlinth(solids, plan);

    landmark.solidGroups.add(facesOf(apse));
    landmark.solidGroups.add(pinnaclesOf(apse));
    landmark.solidGroups.add(hipsOf(apse));
}

// Only the bay that the ambulatory leaves free has a window.
void addChapelSides(Landmark& landmark)
{
    constexpr auto window = 50.97f;
    constexpr auto pier = 48.17f;

    for (auto side: {-1.f, 1.f})
    {
        auto group = SolidGroup {.places = {{{}, side * towardsMadison * 0.5f}}};
        addWindow(group.solids,
                  {side * window, 5.59f, 3.685f, 11.39f, halfChapel, 0.09f});
        group.solids.add(buttress({side * pier, halfChapel}, 0.892f, 17.94f));
        addPinnacle(
            group.solids, {side * pier, 17.46f, halfChapel + 0.02f}, 0.781f, 5.4f);
        landmark.solidGroups.add(std::move(group));
    }
}

void addSmallSpire(Landmark& landmark)
{
    auto spire = SolidGroup {.places = {{{0.f, chapelApse.middle}}}};
    auto addRound = [&](eacp::Vector<Lathe::Ring> profile, Shapes::SrgbColour colour)
    {
        spire.solids.add({.shape = Lathe {.profile = std::move(profile), .sides = 8},
                          .colour = colour});
    };

    addRound({{21.51f, 1.24f}, {24.63f, 0.97f}}, copper);
    addRound({{24.4f, 1.18f}, {24.8f, 1.16f}}, copper);
    addRound({{24.56f, 0.95f}, {28.12f, 0.84f}}, shade);
    addRound({{28.06f, 1.14f}, {34.74f, 0.062f}}, copper);
    addCross(spire.solids, {0.f, 34.67f, 0.f}, 1.63f);

    landmark.solidGroups.add(std::move(spire));
}

void addLadyChapel(Landmark& landmark)
{
    constexpr auto length = chapelWest - chapelApse.middle;
    constexpr auto middle = (chapelWest + chapelApse.middle) * 0.5f;

    auto plan = Towers::centredBlock({0.f, middle}, 2.f * halfChapel, length);
    auto& solids = landmark.solids;

    addWalls(landmark, plan, 0.f, chapelEaves, copper);
    addPlinth(solids, plan);
    addCourse(solids, plan, {17.28f, 17.52f, 0.28f, trim});
    solids.add(
        {.shape = gable({{0.f, chapelEaves, middle}, 2.f * halfChapelRoof, length},
                        chapelRise,
                        Ridge::outwards),
         .colour = copper});

    addChapelSides(landmark);
    addApse(landmark, chapelApse);
    addSmallSpire(landmark);
}
} // namespace

void addEastEnd(Landmark& landmark)
{
    addApse(landmark, sanctuary);
    addApse(landmark, ambulatory);
    addLadyChapel(landmark);
}
} // namespace blendiny::Landmarks::StPatrick
