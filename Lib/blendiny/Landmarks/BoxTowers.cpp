#include "LandmarkEntries.h"
#include "TierStack.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

// The towers that the city's data describes as a single box. Their sizes, and the
// colours that are written out here, are from districts/billionaires.js,
// fortySecond.js, hudson.js and wallSouth.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::BoxTowers
{
namespace
{
using namespace Towers;

using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;
using World::Ring;

constexpr auto quarterTurn = std::numbers::pi_v<float> * 0.5f;

Landmark centralParkTower()
{
    constexpr auto podiumTop = 36.89f;
    constexpr auto cantileverBottom = 88.f;
    constexpr auto lowerTerrace = 184.05f;
    constexpr auto upperTerrace = 296.7f;
    constexpr auto crownBottom = 429.38f;
    constexpr auto top = 472.4f;

    auto stack = Stack {.look = glassWalls(5), .storeys = {4.65f, 8.68f}};

    stack.add({{-12.01f, 30.75f},
               {33.22f, 30.75f},
               {33.22f, -30.63f},
               {-25.79f, -30.3f},
               {-25.79f, 0.86f},
               {-41.8f, 0.86f},
               {-41.8f, 16.15f},
               {-12.01f, 16.15f}},
              0.f,
              podiumTop);

    stack.add(block(-8.28f, -20.96f, 10.42f, -8.04f), podiumTop, 125.81f);
    stack.add(block(10.43f, -20.96f, 33.27f, 16.05f), podiumTop, cantileverBottom);

    stack.add({{10.43f, 16.05f},
               {33.27f, 16.05f},
               {33.27f, 6.45f},
               {41.87f, 6.45f},
               {41.87f, -17.37f},
               {33.27f, -17.37f},
               {33.27f, -20.96f},
               {10.43f, -20.96f}},
              cantileverBottom,
              lowerTerrace);

    stack.add({{10.43f, 7.72f},
               {33.27f, 7.72f},
               {33.27f, 6.45f},
               {41.87f, 6.45f},
               {41.87f, -17.37f},
               {33.27f, -17.37f},
               {33.27f, -20.96f},
               {10.43f, -20.96f}},
              lowerTerrace,
              upperTerrace);

    stack.add({{13.66f, 6.59f},
               {35.96f, 6.59f},
               {35.96f, 0.08f},
               {41.87f, 0.08f},
               {41.87f, -15.88f},
               {33.27f, -15.88f},
               {33.27f, -20.96f},
               {15.35f, -20.96f},
               {15.35f, -15.87f},
               {10.43f, -15.87f},
               {10.43f, 2.12f},
               {13.66f, 2.12f}},
              upperTerrace,
              crownBottom);

    stack.add({{15.35f, 1.94f},
               {34.25f, 1.94f},
               {34.25f, -15.87f},
               {33.31f, -15.87f},
               {33.31f, -20.96f},
               {15.35f, -20.96f}},
              crownBottom,
              top);

    return {.name = "Central Park Tower",
            .bins = {1090180},
            .frame = {{-1176.445f, -5021.338f}, gridTurn},
            .tiers = std::move(stack.tiers),
            .solids = {soffit(block(33.27f, -17.37f, 41.87f, 6.45f),
                              cantileverBottom,
                              {0xb5, 0xbe, 0xc1})}};
}

void addSteinwayHall(Stack& stack)
{
    constexpr auto shopRoof = 16.9f;
    constexpr auto northWingTop = 35.88f;
    constexpr auto hallTop = 47.78f;
    constexpr auto hallAxis = -5.6f;

    stack.add(block(-15.15f, -30.6f, 15.1f, 30.6f), 0.f, shopRoof);
    stack.add(block(-15.11f, 5.08f, 3.92f, 30.28f), shopRoof, hallTop);
    stack.add(block(-15.05f, -18.19f, -3.07f, 6.53f), shopRoof, hallTop);
    stack.add(block(-15.11f, -29.98f, 15.1f, -17.66f), shopRoof, northWingTop);
    stack.add(block(-14.98f, -27.09f, 14.98f, -17.57f), northWingTop, hallTop);

    stack.add(centredBlock({hallAxis, 15.51f}, 15.52f, 18.48f), hallTop, 59.73f);
    stack.add(centredBlock({hallAxis, 15.11f}, 11.62f, 13.92f), 59.73f, 63.84f);
    stack.add(centredBlock({hallAxis, 15.11f}, 6.42f, 7.11f), 63.84f, 68.5f);
}

Landmark steinwayTower()
{
    struct Step
    {
        float bottom;
        float depth;
    };

    // Only the south wall steps back.
    constexpr auto north = -17.72f;
    constexpr auto west = -3.13f;
    constexpr auto east = 14.93f;
    constexpr auto top = 435.3f;
    constexpr auto steps = std::array {Step {16.9f, 23.26f},
                                       Step {223.8f, 21.81f},
                                       Step {255.8f, 20.16f},
                                       Step {282.5f, 18.46f},
                                       Step {307.8f, 16.78f},
                                       Step {328.6f, 15.11f},
                                       Step {348.6f, 13.44f},
                                       Step {366.5f, 11.79f},
                                       Step {381.7f, 10.1f},
                                       Step {394.f, 8.42f},
                                       Step {406.3f, 6.76f},
                                       Step {416.f, 5.06f},
                                       Step {424.6f, 3.41f},
                                       Step {431.1f, 1.73f}};

    // Edges of a block().
    constexpr auto southSide = 0;
    constexpr auto northSide = 2;

    const auto darkGlass = glassWalls(4);

    auto stack = Stack {.look = {.type = olderOfficeWalls, .tint = 19},
                        .storeys = {4.74f, 6.5f}};
    addSteinwayHall(stack);
    stack.look.tint = 21;

    for (auto index = std::size_t {0}; index < steps.size(); ++index)
    {
        auto [bottom, depth] = steps[index];
        auto end = index + 1 < steps.size() ? steps[index + 1].bottom : top;
        auto& tier = stack.add(block(west, north, east, north + depth), bottom, end);

        // The narrow sides are stone.
        tier.faces[southSide].look = darkGlass;
        tier.faces[northSide].look = darkGlass;
    }

    return {.name = "111 West 57th Street",
            .bins = {1023728},
            .frame = {{-838.398f, -5041.766f}, gridTurn},
            .tiers = std::move(stack.tiers)};
}

// One of the glass volumes on the roof, which lean inwards.
void addPeak(
    Stack& stack, PointXZ centre, float width, float depth, float bottom, float top)
{
    stack.addLeaning(centredBlock(centre, width, depth),
                     centredBlock({centre.x + 0.8f, centre.z + 0.917f},
                                  width - 1.621f,
                                  depth - 1.879f),
                     bottom,
                     top);
}

Landmark oneVanderbilt()
{
    constexpr auto lobbyTop = 11.681f;
    constexpr auto cantileverTop = 24.091f;
    constexpr auto shaftBottom = 50.871f;
    constexpr auto shaftTop = 303.64f;
    constexpr auto observatoryTop = 334.724f;

    // Its south front draws back from the street towards Grand Central.
    auto foot = Ring {{-32.57f, -30.26f},
                      {-32.57f, 29.87f},
                      {-22.f, 29.87f},
                      {1.f, 25.473f},
                      {31.84f, 20.49f},
                      {31.84f, 1.43f},
                      {30.44f, 1.43f},
                      {30.44f, -30.26f}};
    auto wide = Ring {{-32.85f, -30.26f},
                      {-32.85f, 29.829f},
                      {-22.f, 29.829f},
                      {1.f, 29.829f},
                      {32.841f, 29.829f},
                      {32.841f, 1.43f},
                      {32.428f, 1.43f},
                      {32.428f, -30.26f}};
    auto narrow = Ring {{-23.337f, -20.241f},
                        {-23.337f, 19.088f},
                        {-17.984f, 19.088f},
                        {1.f, 19.088f},
                        {21.742f, 19.088f},
                        {21.742f, 1.43f},
                        {21.168f, 1.43f},
                        {21.168f, -20.241f}};

    auto stack = Stack {.look = glassWalls(1), .storeys = {5.06f, lobbyTop}};
    stack.add(foot, 0.f, lobbyTop);
    stack.addLeaning(foot, wide, lobbyTop, cantileverTop);
    stack.add(wide, cantileverTop, shaftBottom);
    stack.addLeaning(wide, narrow, shaftBottom, shaftTop);
    stack.add(centredBlock({-0.806f, -0.6735f}, 43.642f, 38.361f),
              shaftTop,
              observatoryTop);

    addPeak(stack, {-0.881f, -3.052f}, 42.02f, 32.02f, observatoryTop, 344.88f);
    addPeak(stack, {-8.3765f, -3.5155f}, 25.207f, 28.661f, 344.88f, 369.013f);
    addPeak(stack, {11.4395f, -2.854f}, 15.399f, 26.348f, 344.88f, 357.899f);
    addPeak(stack, {-8.908f, -3.989f}, 17.722f, 23.296f, 369.013f, 379.665f);
    addPeak(stack, {-8.1775f, -4.8055f}, 11.413f, 17.829f, 379.665f, 392.475f);
    addPeak(stack, {-7.8105f, -7.9465f}, 8.217f, 9.327f, 392.475f, 397.114f);

    auto spire = Solid {.shape = Lathe {.profile = {{396.f, 0.f},
                                                    {396.f, 1.053f},
                                                    {404.82f, 1.053f},
                                                    {404.82f, 0.679f},
                                                    {416.63f, 0.679f},
                                                    {416.63f, 0.374f},
                                                    {427.043f, 0.374f},
                                                    {427.043f, 0.f}},
                                        .sides = 12},
                        .colour = {0xd6, 0xdb, 0xd6}};

    return {.name = "One Vanderbilt",
            .bins = {1090825},
            .frame = {{-191.636f, -3875.65f}, gridTurn},
            .tiers = std::move(stack.tiers),
            .solidsAxis = {-7.623f, -7.913f},
            .solids = {std::move(spire)},
            .streetWalls = {foot}};
}

// The square tower of 432 Park Avenue: six windows on every side, between
// concrete columns and beams, and five pairs of open floors.
namespace ParkTower
{
constexpr auto axis = PointXZ {-19.34f, 1.23f};
constexpr auto width = 28.4f;
constexpr auto top = 425.5f;
constexpr auto numStoreys = 90;
constexpr auto numBays = 6;
constexpr auto storeyHeight = (top - 1.64f) / (float) numStoreys;
constexpr auto bayWidth = width / (float) numBays;
constexpr auto windowSize = 3.07f;
constexpr auto openStoreys = std::array {20, 34, 48, 64, 78};

constexpr auto frameFront = width * 0.5f;
constexpr auto frameBack = frameFront - 0.86f;
constexpr auto concrete = SrgbColour {0xe0, 0xe0, 0xd9};

Solid bar(float left, float right, float bottom, float barTop)
{
    return {.shape = Slab {.outline = {{left, bottom},
                                       {right, bottom},
                                       {right, barTop},
                                       {left, barTop}},
                           .back = frameBack,
                           .front = frameFront},
            .colour = concrete,
            .copies = 4};
}

eacp::Vector<Solid> frame()
{
    auto bars = eacp::Vector<Solid> {};
    constexpr auto halfColumn = (bayWidth - windowSize) * 0.5f;
    constexpr auto halfBeam = (storeyHeight - windowSize) * 0.5f;

    for (auto column = 0; column <= numBays; ++column)
    {
        auto middle = (float) column * bayWidth - frameFront;
        bars.add(bar(std::max(middle - halfColumn, -frameFront),
                     std::min(middle + halfColumn, frameFront),
                     0.f,
                     top));
    }

    for (auto storey = 1; storey <= numStoreys; ++storey)
    {
        auto middle = (float) storey * storeyHeight;
        auto beamTop = storey == numStoreys ? top : middle + halfBeam;
        bars.add(bar(-frameFront, frameFront, middle - halfBeam, beamTop));
    }

    constexpr auto halfSlab = 0.42f;
    constexpr auto slabWidth = width - 0.26f;
    auto slab = centredBlock({}, slabWidth, slabWidth);

    for (auto open: openStoreys)
        for (auto storey: {open, open + 2})
        {
            auto middle = (float) storey * storeyHeight;
            bars.add({.shape = Frustum {.bottom = middle - halfSlab,
                                        .top = middle + halfSlab,
                                        .lower = slab,
                                        .upper = slab},
                      .colour = concrete});
        }

    return bars;
}

void addShaft(Stack& stack)
{
    constexpr auto windowsBehindFront = 0.35f;
    constexpr auto glassWidth = width - 2.f * windowsBehindFront;
    constexpr auto coreWidth = 18.5f;
    constexpr auto coreColour = SrgbColour {0x8b, 0x89, 0x83};

    auto bottom = 0.f;

    for (auto open: openStoreys)
    {
        auto openBottom = (float) open * storeyHeight;
        auto openTop = (float) (open + 2) * storeyHeight;

        stack.add(centredBlock(axis, glassWidth, glassWidth), bottom, openBottom);
        makeBlank(
            stack.add(centredBlock(axis, coreWidth, coreWidth), openBottom, openTop),
            coreColour);
        bottom = openTop;
    }

    constexpr auto roofBehindParapet = (float) (numStoreys - 1) * storeyHeight;
    stack.add(centredBlock(axis, glassWidth, glassWidth), bottom, roofBehindParapet);
}

// Two rows in the plaza, without Blendi's birches.
void addPlanters(eacp::Vector<Solid>& solids)
{
    constexpr auto planterWall = SrgbColour {0xaa, 0xa7, 0x9c};
    constexpr auto planting = SrgbColour {0x51, 0x57, 0x39};

    // Reaches into the ground, which is not level.
    constexpr auto bottom = -0.8f;

    auto addPlanter = [&](float x, float z)
    {
        auto centre = PointXZ {x - axis.x, z - axis.z};
        solids.add(blockBetween(centre, 3.1f, 4.8f, bottom, 0.51f, planterWall));
        solids.add(blockBetween(centre, 2.88f, 4.48f, 0.51f, 0.575f, planting));
    };

    for (auto x: {-35.75f, -32.5f, -29.25f})
        addPlanter(x, 22.7f);

    for (auto x: {-3.84f, -0.38f, 3.08f, 6.54f})
        addPlanter(x, 17.4f);
}
} // namespace ParkTower

Landmark parkAvenue432()
{
    constexpr auto limestone = SrgbColour {0xc9, 0xc5, 0xba};
    constexpr auto frostedGlass = SrgbColour {0xc8, 0xd2, 0xd6};
    constexpr auto cubeBottom = 10.f;
    constexpr auto cubeCentre = PointXZ {30.52f, 20.29f};

    auto stack =
        Stack {.look = glassWalls(3),
               .storeys = {ParkTower::storeyHeight, ParkTower::storeyHeight}};
    ParkTower::addShaft(stack);

    stack.storeys = {5.1f, 5.1f};
    stack.add(block(-34.45f, -30.58f, -5.75f, -13.f), 0.f, 20.6f);
    makeBlank(stack.add(block(-41.8f, -30.6f, -34.5f, 13.7f), 0.f, 12.68f),
              limestone);
    stack.add(centredBlock(cubeCentre, 20.1f, 17.6f), 0.f, cubeBottom);
    makeBlank(stack.add(centredBlock(cubeCentre, 22.f, 19.6f), cubeBottom, 30.46f),
              frostedGlass);

    // Its north side lies below the tower and the delivery wing. It meets the
    // sidewalks, a metre beyond Blendi's.
    auto plaza = Ring {{-41.7f, 13.f},
                       {-41.7f, 31.7f},
                       {43.2f, 32.f},
                       {42.6f, 9.5f},
                       {-3.95f, 11.f}};

    constexpr auto cubeFromAxis =
        PointXZ {cubeCentre.x - ParkTower::axis.x, cubeCentre.z - ParkTower::axis.z};
    auto solids = ParkTower::frame();
    solids.add(
        soffit(centredBlock(cubeFromAxis, 22.f, 19.6f), cubeBottom, frostedGlass));
    ParkTower::addPlanters(solids);

    return {.name = "432 Park Avenue",
            .bins = {1088817, 1035787},
            .frame = {{-213.987f, -4989.732f}, gridTurn},
            .tiers = std::move(stack.tiers),
            .solidsAxis = ParkTower::axis,
            .solids = std::move(solids),
            .streetWalls = {block(-33.57f, -13.f, -5.13f, 15.45f),
                            {{-41.81f, -30.7f},
                             {-4.48f, -30.7f},
                             {-4.48f, -13.f},
                             {-34.f, -13.f},
                             {-34.f, 13.9f},
                             {-41.81f, 13.9f}},
                            block(19.39f, 10.41f, 41.66f, 30.18f),
                            block(-37.26f, 20.28f, -27.7f, 25.11f),
                            block(-5.44f, 15.f, 8.11f, 19.81f)},
            .paving = {std::move(plaza)}};
}

constexpr auto hudsonYardsFrame = Frame {{-1921.668f, -2878.565f}, gridTurn};

// The roof slopes down from its south-east corner and is cut into level slices.
void addSlopingCrown(Stack& stack)
{
    constexpr auto west = 105.f;
    constexpr auto east = 154.f;
    constexpr auto north = -103.f;
    constexpr auto south = -61.5f;

    constexpr auto lowestCorner = 359.1f;
    constexpr auto southWestCorner = 367.8f;
    constexpr auto northWestCorner = 371.9f;
    constexpr auto highestCorner = 395.f;

    // Keeps two corners that meet apart, so that every edge has a direction.
    constexpr auto apart = 0.03f;

    stack.addLeaning({{west, south},
                      {east, south},
                      {east, north + apart},
                      {east - apart, north},
                      {west, north}},
                     {{west, south},
                      {east, south},
                      {east, -92.94f},
                      {120.7f, north},
                      {west, north}},
                     lowestCorner,
                     southWestCorner);

    stack.addLeaning({{west, south},
                      {east, south},
                      {east, -92.94f},
                      {120.7f, north},
                      {west, north}},
                     {{112.4f, south},
                      {east, south},
                      {east, -88.2f},
                      {west + apart, north},
                      {west, north}},
                     southWestCorner,
                     northWestCorner);

    stack.addLeaning({{112.4f, south}, {east, south}, {east, -88.2f}, {west, north}},
                     {{east - 0.1f, south},
                      {east, south},
                      {east, south - 0.1f},
                      {east - 0.1f, south - 0.1f}},
                     northWestCorner,
                     highestCorner);
}

Landmark hudsonYards30()
{
    auto corners = [](PointXZ northWest,
                      PointXZ northEast,
                      PointXZ southEast,
                      PointXZ southWest)
    { return Ring {southWest, southEast, northEast, northWest}; };

    constexpr auto podiumTop = 43.5f;
    constexpr auto lowerSetback = 106.f;
    constexpr auto upperSetback = 251.f;
    constexpr auto shaftTop = 345.f;
    auto roof =
        corners({105.f, -103.f}, {154.f, -103.f}, {154.f, -61.5f}, {105.f, -61.5f});

    auto stack = Stack {.look = glassWalls(3), .storeys = {4.34f, 8.2f}};
    stack.add({{55.8f, -103.1f},
               {164.f, -105.5f},
               {162.7f, 55.85f},
               {56.2f, 55.5f},
               {56.2f, 52.95f},
               {51.6f, 52.8f},
               {54.5f, 39.8f},
               {45.8f, 40.f}},
              0.f,
              podiumTop);

    stack.addLeaning(
        corners({56.f, -102.f}, {162.f, -105.f}, {162.f, -47.f}, {54.f, -46.f}),
        corners({59.f, -102.f}, {162.f, -105.f}, {162.f, -47.f}, {57.f, -46.f}),
        podiumTop,
        lowerSetback);
    stack.addLeaning(
        corners({86.f, -102.f}, {161.f, -104.f}, {161.f, -46.f}, {84.f, -46.f}),
        corners({95.f, -102.f}, {157.f, -104.f}, {157.f, -50.f}, {94.f, -50.f}),
        lowerSetback,
        upperSetback);
    stack.addLeaning(
        corners({99.f, -102.f}, {157.f, -104.f}, {157.f, -57.f}, {98.f, -57.f}),
        roof,
        upperSetback,
        shaftTop);
    stack.add(roof, shaftTop, 359.1f);
    addSlopingCrown(stack);

    return {.name = "30 Hudson Yards",
            .bins = {1088961},
            .frame = hudsonYardsFrame,
            .tiers = std::move(stack.tiers)};
}

Ring withCutCorners(float west, float north, float east, float south)
{
    constexpr auto cut = 4.f;

    return {{west, north + cut},
            {west, south - cut},
            {west + cut, south},
            {east - cut, south},
            {east, south - cut},
            {east, north + cut},
            {east - cut, north},
            {west + cut, north}};
}

Landmark hudsonYards35()
{
    struct Step
    {
        float top;
        float west;
        float north;
        float east;
        float south;
    };

    constexpr auto lobbyTop = 7.6f;
    constexpr auto steps = std::array {Step {54.f, -77.f, -105.f, -30.f, -49.f},
                                       Step {84.f, -76.f, -104.f, -33.f, -54.f},
                                       Step {135.f, -74.f, -101.f, -35.f, -57.f},
                                       Step {199.f, -73.f, -98.f, -36.f, -60.f},
                                       Step {232.f, -71.f, -97.f, -38.f, -61.f},
                                       Step {263.f, -70.f, -96.f, -39.f, -64.f},
                                       Step {282.f, -68.f, -95.f, -40.f, -65.f},
                                       Step {305.f, -67.f, -94.f, -40.f, -66.f}};

    auto stack = Stack {.look = {.seed = 1, .type = midCenturyWalls, .tint = 18},
                        .storeys = {3.57f, lobbyTop}};

    // The surveyed plot, a little wider than the tower on it.
    stack.add({{-77.4f, -48.55f},
               {-30.45f, -48.45f},
               {-25.05f, -105.7f},
               {-77.05f, -106.3f}},
              0.f,
              lobbyTop);

    auto bottom = lobbyTop;

    for (auto [top, west, north, east, south]: steps)
    {
        stack.add(withCutCorners(west, north, east, south), bottom, top);
        bottom = top;
    }

    return {.name = "35 Hudson Yards",
            .bins = {1091590},
            .frame = hudsonYardsFrame,
            .tiers = std::move(stack.tiers)};
}

Landmark threeWorldTrade()
{
    constexpr auto podiumTop = 55.47f;
    constexpr auto wingsTop = 259.94f;
    constexpr auto depth = 44.8f;
    constexpr auto centre = PointXZ {};
    constexpr auto coating = 9;

    auto stack = Stack {.look = glassWalls(0, coating), .storeys = {4.02f, 6.9f}};

    // As surveyed.
    stack.add({{-16.16f, -27.2f},  {-51.63f, -27.19f}, {-41.3f, 30.01f},
               {-16.34f, 30.f},    {-16.33f, 26.32f},  {-13.3f, 26.31f},
               {-13.29f, 28.04f},  {-11.67f, 28.03f},  {-11.67f, 32.2f},
               {39.7f, 32.18f},    {39.69f, 28.13f},   {41.96f, 28.13f},
               {41.96f, 17.76f},   {44.53f, 17.77f},   {44.52f, -14.67f},
               {40.51f, -14.67f},  {40.5f, -28.02f},   {27.79f, -28.02f},
               {27.8f, -29.31f},   {-11.34f, -29.3f},  {-11.33f, -24.95f},
               {-13.04f, -24.96f}, {-13.04f, -23.56f}, {-16.16f, -23.56f}},
              0.f,
              podiumTop);
    stack.add(centredBlock(centre, 73.5f, depth), podiumTop, wingsTop);
    stack.add(centredBlock(centre, 64.8f, depth), wingsTop, 282.7f);
    stack.add(centredBlock(centre, 53.28f, depth), 282.7f, 328.64f);

    constexpr auto numCrosses = 8;
    constexpr auto crossHeight = (wingsTop - podiumTop) / (float) numCrosses;
    constexpr auto toCorner = 21.862f;
    constexpr auto fromAxis = 37.184f;
    auto braces = eacp::Vector<Solid> {};

    for (auto cross = 0; cross < numCrosses; ++cross)
        for (auto side: {-1.f, 1.f})
        {
            auto bottom = podiumTop + crossHeight * (float) cross;
            braces.add(
                {.shape = Beam {{side * toCorner, bottom, fromAxis},
                                {-side * toCorner, bottom + crossHeight, fromAxis},
                                1.f},
                 .colour = {0xbc, 0xc5, 0xc2},
                 .copies = 2,
                 .firstTurn = quarterTurn});
        }

    return {.name = "3 World Trade Center",
            .bins = {1088797},
            .frame = {{-35.4f, 1559.64f}, 0.107f},
            .tiers = std::move(stack.tiers),
            .solidsAxis = centre,
            .solids = std::move(braces)};
}

// One of the five upright blades of 53 West 53rd Street. Both its fronts lean
// towards a ridge of its own.
struct Blade
{
    PointXZ at(float x, float height, float side) const
    {
        constexpr auto halfRidge = 0.393f;
        auto climbed = (height - bladesBottom) / (top - bladesBottom);
        auto leaned = 0.49f * climbed + 0.51f * std::pow(climbed, 2.23f);
        auto foot = side > 0.f ? south : north;

        return {x, foot + (ridge + side * halfRidge - foot) * leaned};
    }

    Ring outlineAt(float height) const
    {
        return {at(west, height, 1.f),
                at(east, height, 1.f),
                at(east, height, -1.f),
                at(west, height, -1.f)};
    }

    static constexpr auto bladesBottom = 8.145f;

    float west;
    float east;
    float north;
    float south;
    float top;
    float ridge;
};

void addBraces(eacp::Vector<Solid>& solids,
               const Blade& blade,
               float bottom,
               float top,
               bool climbsEast)
{
    constexpr auto steel = SrgbColour {0x36, 0x36, 0x37};
    constexpr auto diagonal = 0.8f;
    constexpr auto edge = 0.45f;

    auto addBeam = [&](float fromX, float toX, float side, float thickness)
    {
        auto from = blade.at(fromX, bottom, side);
        auto to = blade.at(toX, top, side);
        solids.add(
            {.shape = Beam {{from.x, bottom, from.z}, {to.x, top, to.z}, thickness},
             .colour = steel});
    };

    for (auto side: {-1.f, 1.f})
    {
        addBeam(blade.west, blade.west, side, edge);
        addBeam(climbsEast ? blade.west : blade.east,
                climbsEast ? blade.east : blade.west,
                side,
                diagonal);
    }
}

Landmark west53rdStreet53()
{
    constexpr auto blades =
        std::array {Blade {-19.41f, -13.41f, 0.18f, 30.56f, 186.f, 14.f},
                    Blade {-13.41f, -6.492f, -30.58f, 30.56f, 289.f, -3.f},
                    Blade {-6.492f, 7.112f, -30.58f, 30.56f, 320.f, -5.f},
                    Blade {7.112f, 11.649f, -30.58f, -0.084f, 274.f, -9.f},
                    Blade {11.649f, 19.39f, -30.58f, -12.27f, 195.f, -19.f}};
    constexpr auto joints =
        std::array {34.f, 62.f, 94.f, 138.f, 188.f, 223.f, 249.f, 272.f, 295.f};
    constexpr auto shortestSlice = 14.f;

    auto stack =
        Stack {.look = glassWalls(2), .storeys = {4.11f, Blade::bladesBottom}};
    auto braces = eacp::Vector<Solid> {};

    stack.add({{-19.41f, 30.56f},
               {7.112f, 30.56f},
               {7.112f, -0.084f},
               {19.401f, -0.084f},
               {19.401f, -7.313f},
               {11.7f, -7.313f},
               {11.7f, -12.27f},
               {19.39f, -12.27f},
               {19.39f, -30.58f},
               {-13.41f, -30.58f},
               {-13.41f, 0.18f},
               {-19.41f, 0.18f}},
              0.f,
              Blade::bladesBottom);

    auto climbsEast = false;

    for (auto& blade: blades)
    {
        auto bottom = Blade::bladesBottom;

        auto addSlice = [&](float top)
        {
            stack.addLeaning(
                blade.outlineAt(bottom), blade.outlineAt(top), bottom, top);
            addBraces(braces, blade, bottom, top, climbsEast);
            climbsEast = !climbsEast;
            bottom = top;
        };

        for (auto joint: joints)
            if (joint < blade.top - shortestSlice)
                addSlice(joint);

        addSlice(blade.top);
    }

    return {.name = "53 West 53rd Street",
            .bins = {1090777},
            .frame = {{-692.307f, -4720.043f}, gridTurn},
            .tiers = std::move(stack.tiers),
            .solidsAxis = {},
            .solids = std::move(braces)};
}
} // namespace
} // namespace blendiny::Landmarks::BoxTowers

namespace blendiny::Landmarks
{
eacp::Vector<Landmark> boxTowers()
{
    using namespace BoxTowers;

    return {centralParkTower(),
            steinwayTower(),
            oneVanderbilt(),
            parkAvenue432(),
            hudsonYards30(),
            threeWorldTrade(),
            west53rdStreet53(),
            hudsonYards35()};
}
} // namespace blendiny::Landmarks
