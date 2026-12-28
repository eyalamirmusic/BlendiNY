#include "StPatrick.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

namespace blendiny::Landmarks::StPatrick
{
namespace
{
// The plan, heights and colours are from districts/patrick.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto quarterTurn = eacp::Maths::radians(90.f);
constexpr auto halfTurn = eacp::Maths::radians(180.f);

// Of the copper roofs over the aisles and the lower part of the transept.
constexpr auto leanToRise = 3.64f;
constexpr auto halfLeanToTop = 8.05f;

constexpr auto transeptEnd = 22.94f;
constexpr auto halfTransept = 8.135f;

// Of the lower part of the transept.
constexpr auto transeptBaseEnd = 23.f;
constexpr auto halfTranseptBase = 15.33f;

// Where walls that rise out of a lower roof start, hidden below it.
constexpr auto belowTheLeanTo = 15.f;

// Alike on both sides of the nave, around the middle of its bays.
SolidGroup onBothSides(float middle)
{
    return {.places = {{{0.f, middle}, quarterTurn}, {{0.f, middle}, -quarterTurn}}};
}

// The wall in front of a copper roof's end.
Solid leanToEnd(float halfFoot, float wall)
{
    constexpr auto aboveTheRoof = 0.3f;
    constexpr auto low = aisleTop + aboveTheRoof;
    constexpr auto high = low + leanToRise;

    return {.shape = Slab {.outline = {{-halfFoot, belowTheLeanTo},
                                       {halfFoot, belowTheLeanTo},
                                       {halfFoot, low},
                                       {halfLeanToTop, high},
                                       {-halfLeanToTop, high},
                                       {-halfFoot, low}},
                           .back = wall - 0.3f,
                           .front = wall + 0.06f},
            .colour = stone};
}

struct Aisles
{
    float middle() const { return (east + west) * 0.5f; }
    float length() const { return west - east; }
    float bayWidth() const { return length() / (float) numBays; }

    World::Ring plan() const
    {
        return Towers::block(-halfWidth, east, halfWidth, west);
    }

    float halfWidth = 0.f;
    float east = 0.f;
    float west = 0.f;
    int numBays = 0;
};

constexpr auto naveAisles = Aisles {18.83f, 15.32f, 49.07f, 5};
constexpr auto sanctuaryAisles = Aisles {18.39f, sanctuaryEastWall, -15.3f, 3};

// Both lean-to roofs and what is between them, hidden in the nave. It runs on into
// the transept, whose own copper roof it meets in a valley.
Solid aisleRoof(const Aisles& aisles)
{
    auto isWest = aisles.west > 0.f;
    auto from = isWest ? 0.f : aisles.east;
    auto to = isWest ? aisles.west : 0.f;
    auto width = 2.f * aisles.halfWidth;

    return {.shape = hip({{0.f, aisleTop, (from + to) * 0.5f}, width, to - from},
                         leanToRise,
                         {2.f * halfLeanToTop, to - from}),
            .colour = copper};
}

void addFlyingButtresses(eacp::Vector<Solid>& solids, float across, float wall)
{
    constexpr auto thickness = 0.36f;
    constexpr auto insideTheNave = halfNave - 0.2f;

    solids.add(
        {.shape =
             Beam {{across, 15.7f, wall}, {across, 19.5f, insideTheNave}, thickness},
         .colour = stone});
    solids.add(
        {.shape =
             Beam {{across, 17.4f, wall}, {across, 21.4f, insideTheNave}, thickness},
         .colour = dove});
}

void addAisleButtress(eacp::Vector<Solid>& solids, float across, float wall)
{
    constexpr auto top = 13.8f;

    solids.add(buttress({across, wall}, 1.33f, top));
    addPinnacle(solids, {across, top, wall + 0.07f}, 0.932f, 7.02f);
    addFlyingButtresses(solids, across, wall);
}

void addAisles(Landmark& landmark, const Aisles& aisles)
{
    addWalls(landmark, aisles.plan(), 0.f, aisleTop, copper);
    landmark.solids.add(aisleRoof(aisles));
    addPlinth(landmark.solids, aisles.plan());
    addCourse(landmark.solids, aisles.plan(), {14.02f, 14.46f, 0.32f, trim});

    auto group = onBothSides(aisles.middle());
    auto wall = aisles.halfWidth;
    auto bay = aisles.bayWidth();

    for (auto index = 0; index < aisles.numBays; ++index)
    {
        auto across = ((float) index + 0.5f) * bay - aisles.length() * 0.5f;
        addWindow(group.solids, {across, 4.46f, 4.12f, 8.24f, wall, 0.07f});
        addGablet(group.solids, {across, 13.05f, bay * 0.788f, 3.61f, wall, 0.4f});

        if (index > 0)
            addAisleButtress(group.solids, across - bay * 0.5f, wall);
    }

    landmark.solidGroups.add(std::move(group));
}

// The nave's upper walls, between the aisles' roofs and its own.
struct Clerestory
{
    float east = 0.f;
    float west = 0.f;
    int numBays = 0;
};

void addClerestory(Landmark& landmark, const Clerestory& clerestory)
{
    auto [east, west, numBays] = clerestory;
    auto length = west - east;
    auto bay = length / (float) numBays;
    auto group = onBothSides((east + west) * 0.5f);
    auto& solids = group.solids;

    solids.add(
        {.shape = box({0.f, 21.27f, halfNave + 0.14f}, {length, 0.41f, 0.416f}),
         .colour = dove});

    for (auto index = 0; index < numBays; ++index)
    {
        auto across = ((float) index + 0.5f) * bay - length * 0.5f;
        addWindow(solids, {across, 22.48f, 4.445f, 7.95f, halfNave, 0.05f});
        addGablet(solids, {across, 31.68f, bay * 0.84f, 3.6f, halfNave, 0.35f});

        if (index == 0)
            continue;

        auto pier = across - bay * 0.5f;
        solids.add(
            {.shape = box({pier, 25.8f, halfNave + 0.26f}, {1.01f, 14.97f, 0.89f}),
             .colour = stone});
        addPinnacle(solids, {pier, 32.75f, halfNave + 0.18f}, 0.89f, 6.56f);
    }

    landmark.solidGroups.add(std::move(group));
}

Solid slateRoof(const RoofBase& base, Ridge ridge)
{
    return {.shape = gable(base, roofRise, ridge), .colour = slate};
}

// Along the ridge, a little above it.
Solid ridgeCap(World::PointXZ centre, float width, float depth)
{
    constexpr auto top = naveEaves + roofRise;

    return Towers::blockBetween(
        centre, width, depth, top - 0.13f, top + 0.21f, stone);
}

constexpr auto gutter = Course {31.55f, 31.94f, 0.22f, trim};
constexpr auto gableWidth = 16.47f;
constexpr auto gableHeight = 10.99f;

void addNave(Landmark& landmark)
{
    constexpr auto middle = (naveWestWall + apseMiddle) * 0.5f;
    constexpr auto length = naveWestWall - apseMiddle;
    constexpr auto ridgeWidth = 0.35f;
    constexpr auto insideTheTowers = 55.f;

    auto plan = Towers::centredBlock({0.f, middle}, 2.f * halfNave, length);
    auto& solids = landmark.solids;
    addWalls(landmark, plan, 0.f, naveEaves, slate);
    addCourse(solids,
              Towers::block(-halfNave, apseMiddle, halfNave, insideTheTowers),
              gutter);
    solids.add(slateRoof({{0.f, naveEaves, middle}, 2.f * halfRoof, length},
                         Ridge::outwards));
    solids.add(ridgeCap({0.f, middle}, ridgeWidth, length));
    solids.add(leanToEnd(naveAisles.halfWidth, naveAisles.west));

    addClerestory(landmark, {8.12f, 49.3f, 6});
    addClerestory(landmark, {-31.67f, -8.14f, 3});
}

// The sides of the transept that face Fifth and Madison Avenue.
void addTranseptSides(Landmark& landmark)
{
    constexpr auto upperMiddle = 15.52f;
    constexpr auto lowerMiddle = 20.58f;

    auto upper = SolidGroup {.places = {{{upperMiddle, 0.f}},
                                        {{-upperMiddle, 0.f}},
                                        {{upperMiddle, 0.f}, halfTurn},
                                        {{-upperMiddle, 0.f}, halfTurn}}};

    for (auto across: {-3.69f, 3.69f})
    {
        addWindow(upper.solids, {across, 22.42f, 4.48f, 7.93f, halfTransept, 0.05f});
        addGablet(upper.solids, {across, 31.43f, 6.f, 3.41f, halfTransept, 0.35f});
    }

    upper.solids.add(
        {.shape = box({0.f, 21.25f, halfTransept + 0.14f}, {14.8f, 0.41f, 0.4f}),
         .colour = dove});
    upper.solids.add(
        {.shape = box({0.f, 26.01f, halfTransept + 0.23f}, {1.04f, 15.41f, 0.84f}),
         .colour = stone});
    addPinnacle(upper.solids, {0.f, 33.55f, halfTransept + 0.14f}, 0.84f, 5.39f);

    auto lower = SolidGroup {.places = {{{lowerMiddle, 0.f}},
                                        {{-lowerMiddle, 0.f}},
                                        {{lowerMiddle, 0.f}, halfTurn},
                                        {{-lowerMiddle, 0.f}, halfTurn}}};
    addWindow(lower.solids, {0.f, 4.53f, 3.095f, 8.19f, halfTranseptBase, 0.07f});

    landmark.solidGroups.add(std::move(upper));
    landmark.solidGroups.add(std::move(lower));
}

void addPortal(eacp::Vector<Solid>& solids)
{
    constexpr auto wall = transeptBaseEnd;

    addGablet(solids, {0.f, 8.53f, 11.5f, 8.93f, wall, 0.35f});
    addWindow(
        solids,
        {0.f, belowTheSidewalks, 6.62f, 12.9f - belowTheSidewalks, wall, 0.45f});
    solids.add(Towers::blockBetween(
        {0.f, wall + 0.3f}, 4.41f, 0.6f, belowTheSidewalks, 6.56f, bronze));
}

// The fronts on 50th and 51st Street.
void addTranseptEnds(Landmark& landmark)
{
    constexpr auto wall = transeptBaseEnd;

    auto group = onBothSides(0.f);
    auto& solids = group.solids;

    solids.add(leanToEnd(halfTranseptBase, wall));
    addGablet(solids, {0.f, naveEaves, gableWidth, gableHeight, transeptEnd, 0.12f});
    addCross(solids, {0.f, 42.64f, transeptEnd}, 2.89f);
    addWindow(solids, {0.f, 14.21f, 8.52f, 17.53f, transeptEnd, 0.25f});
    addPortal(solids);

    for (auto side: {-1.f, 1.f})
    {
        auto aisle = side * 11.24f;
        addWindow(solids, {aisle, 4.25f, 4.08f, 8.295f, wall, 0.15f});
        addGablet(solids, {aisle, 15.06f, 6.91f, 3.78f, wall, 0.3f});
        addWindow(solids, {aisle, 15.61f, 1.6f, 1.9f, wall, 0.4f});

        auto inner = side * 7.18f;
        auto outer = side * 14.18f;
        solids.add(buttress({inner, wall}, 1.86f, 32.42f));
        solids.add(buttress({outer, wall}, 1.49f, 15.27f));
        addPinnacle(solids, {inner, 32.41f, wall + 0.02f}, 1.67f, 11.41f);
        addPinnacle(solids, {outer, 15.21f, wall + 0.02f}, 1.46f, 8.11f);
    }

    landmark.solidGroups.add(std::move(group));
}

void addTransept(Landmark& landmark)
{
    constexpr auto baseLength = 2.f * transeptBaseEnd;
    constexpr auto length = 2.f * transeptEnd;
    constexpr auto goldTop = 44.55f;

    auto base = Towers::centredBlock({}, baseLength, 2.f * halfTranseptBase);
    auto upper = Towers::centredBlock({}, length, 2.f * halfTransept);
    auto& solids = landmark.solids;

    addWalls(landmark, base, 0.f, aisleTop, copper);
    addWalls(landmark, upper, belowTheLeanTo, naveEaves, slate);
    addPlinth(solids, base);
    addCourse(solids, base, {14.02f, 14.46f, 0.32f, trim});
    addCourse(solids, upper, gutter);

    solids.add(
        {.shape = hip({{0.f, aisleTop, 0.f}, baseLength, 2.f * halfTranseptBase},
                      leanToRise,
                      {baseLength, 2.f * halfLeanToTop}),
         .colour = copper});
    solids.add(
        slateRoof({{0.f, naveEaves, 0.f}, length, 2.f * halfRoof}, Ridge::across));
    solids.add(ridgeCap({}, length, 0.35f));

    solids.add({.shape = Beam {{0.f, 41.8f, 0.f}, {0.f, goldTop, 0.f}, 0.2f},
                .colour = bronze});
    addCross(solids, {0.f, 44.f, 0.f}, 2.03f);

    addTranseptSides(landmark);
    addTranseptEnds(landmark);
}
} // namespace

void addBody(Landmark& landmark)
{
    addNave(landmark);
    addAisles(landmark, naveAisles);
    addAisles(landmark, sanctuaryAisles);
    addTransept(landmark);

    landmark.solidGroups.add(
        {.places = {{{}, halfTurn}},
         .solids = {leanToEnd(sanctuaryAisles.halfWidth, -sanctuaryEastWall)}});
}
} // namespace blendiny::Landmarks::StPatrick
