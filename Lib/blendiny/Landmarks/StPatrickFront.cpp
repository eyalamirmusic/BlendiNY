#include "StPatrick.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks::StPatrick
{
namespace
{
// The plan, heights and colours are from districts/patrick.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.

// Of the top step, above the sidewalk.
constexpr auto landing = 1.23f;

// Of a pointed arch, from its right foot to its left.
eacp::Vector<Slab::Corner> archHead(float width, float springing, float rise)
{
    auto outline =
        pointedPanel(
            {.width = width, .height = springing + rise, .rise = rise, .steps = 8})
            .outline;
    auto head = eacp::Vector<Slab::Corner> {};

    for (auto corner = 2; corner < outline.size(); ++corner)
        head.add(outline[corner]);

    return head;
}

// A deep pointed doorway under a gable, in arches that shrink towards the door. Its
// solids stand before a wall through their axis.
struct Porch
{
    static constexpr auto numArches = 3;

    // The first is the outermost.
    static float shareAt(int arch) { return (float) arch / (float) (numArches - 1); }

    float halfOpeningAt(int arch) const
    {
        return halfOpening * (1.f - 0.533f * shareAt(arch));
    }

    float riseAt(int arch) const { return rise * (1.f - 0.53f * shareAt(arch)); }
    float depthAt(int arch) const { return depth * (1.f - 0.85f * shareAt(arch)); }

    eacp::Vector<Slab::Corner> headAt(int arch) const
    {
        return archHead(2.f * halfOpeningAt(arch), springing, riseAt(arch));
    }

    float gableAt(float across) const
    {
        return springing + gableRise * (1.f - std::abs(across) / halfWidth);
    }

    float halfWidth = 0.f;
    float halfOpening = 0.f;
    float springing = 0.f;
    float rise = 0.f;
    float gableRise = 0.f;
    float depth = 0.f;
    float doorWidth = 0.f;
    float pinnacleWidth = 0.f;
    float pinnacleHeight = 0.f;
};

constexpr auto middlePorch = Porch {.halfWidth = 6.27f,
                                    .halfOpening = 5.1f,
                                    .springing = 8.81f,
                                    .rise = 7.6f,
                                    .gableRise = 12.84f,
                                    .depth = 3.03f,
                                    .doorWidth = 3.57f,
                                    .pinnacleWidth = 0.59f,
                                    .pinnacleHeight = 5.12f};

constexpr auto sidePorch = Porch {.halfWidth = 3.82f,
                                  .halfOpening = 3.15f,
                                  .springing = 7.17f,
                                  .rise = 5.f,
                                  .gableRise = 8.46f,
                                  .depth = 2.24f,
                                  .doorWidth = 2.6f,
                                  .pinnacleWidth = 0.47f,
                                  .pinnacleHeight = 3.64f};

void addPorchArch(eacp::Vector<Solid>& solids, const Porch& porch, int arch)
{
    constexpr auto insideTheWall = 0.1f;
    constexpr auto tones = std::array {stone, dove, trim};

    auto tone = tones[(std::size_t) arch];
    auto depth = porch.depthAt(arch);
    auto isOutermost = arch == 0;
    auto inner = porch.headAt(arch);
    auto outer = isOutermost ? inner : porch.headAt(arch - 1);

    if (isOutermost)
        for (auto& corner: outer)
            corner.height = porch.gableAt(corner.across);

    auto addPlate = [&](eacp::Vector<Slab::Corner> outline)
    {
        solids.add({.shape = Slab {.outline = std::move(outline),
                                   .back = -insideTheWall,
                                   .front = depth},
                    .colour = tone});
    };

    for (auto right = 0; right + 1 < inner.size(); ++right)
        addPlate({inner[right + 1], inner[right], outer[right], outer[right + 1]});

    auto from = porch.halfOpeningAt(arch);
    auto to = isOutermost ? porch.halfWidth : porch.halfOpeningAt(arch - 1);
    auto foot = porch.springing;

    if (isOutermost)
    {
        addPlate({{from, foot}, {to, foot}, {from, porch.gableAt(from)}});
        addPlate({{-to, foot}, {-from, foot}, {-from, porch.gableAt(from)}});
    }

    for (auto side: {-1.f, 1.f})
        solids.add(Towers::blockBetween(
            {side * (from + to) * 0.5f, (depth - insideTheWall) * 0.5f},
            to - from,
            depth + insideTheWall,
            belowTheSidewalks,
            foot,
            tone));
}

void addPorch(eacp::Vector<Solid>& solids, const Porch& porch)
{
    constexpr auto innermost = Porch::numArches - 1;
    constexpr auto doorTop = 6.54f;

    for (auto arch = 0; arch < Porch::numArches; ++arch)
        addPorchArch(solids, porch, arch);

    addWindow(solids,
              {.foot = landing,
               .width = 2.f * porch.halfOpeningAt(innermost),
               .height = porch.springing + porch.riseAt(innermost) - landing,
               .proud = 0.1f,
               .rise = porch.riseAt(innermost)});
    solids.add(Towers::blockBetween(
        {0.f, 0.2f}, porch.doorWidth, 0.4f, belowTheSidewalks, doorTop, bronze));

    auto apex = porch.gableAt(0.f);

    for (auto side: {-1.f, 1.f})
    {
        auto corner = side * porch.halfWidth;
        solids.add({.shape = Beam {{corner, porch.springing, porch.depth},
                                   {0.f, apex, porch.depth},
                                   0.34f},
                    .colour = trim});
        addPinnacle(solids,
                    {corner, porch.springing - 0.08f, porch.depth - 0.13f},
                    porch.pinnacleWidth,
                    porch.pinnacleHeight);
    }

    addPinnacle(solids, {0.f, apex - 0.21f, porch.depth - 0.06f}, 0.31f, 1.72f);
}

void addRoseWindow(eacp::Vector<Solid>& solids, float middle, float radius)
{
    auto around = [&](int step, int numSteps, float distance)
    {
        auto turn = eacp::Maths::radians(360.f * (float) step / (float) numSteps);
        return Slab::Corner {distance * std::cos(turn),
                             middle + distance * std::sin(turn)};
    };

    auto addDisc = [&](float share, float proud, Shapes::SrgbColour colour)
    {
        constexpr auto numCorners = 24;
        auto disc = Slab {.back = -0.1f, .front = proud};

        for (auto corner = 0; corner < numCorners; ++corner)
            disc.outline.add(around(corner, numCorners, share * radius));

        solids.add({.shape = std::move(disc), .colour = colour});
    };

    addDisc(1.06f, 0.2f, trim);
    addDisc(0.94f, 0.26f, glass);
    addDisc(0.27f, 0.36f, trim);
    addDisc(0.19f, 0.4f, glass);

    constexpr auto numSpokes = 12;
    constexpr auto beforeWall = 0.26f;

    for (auto spoke = 0; spoke < numSpokes; ++spoke)
    {
        auto from = around(spoke, numSpokes, 0.24f * radius);
        auto to = around(spoke, numSpokes, 0.97f * radius);
        solids.add({.shape = Beam {{from.across, from.height, beforeWall},
                                   {to.across, to.height, beforeWall},
                                   0.036f * radius},
                    .colour = stone});
    }
}

// The wall between the towers, up to the top of its gable.
void addMiddleWall(eacp::Vector<Solid>& solids)
{
    constexpr auto halfWidth = towerAcross - halfTower;
    constexpr auto shoulder = 34.02f;
    constexpr auto top = 45.39f;

    solids.add({.shape = Slab {.outline = {{-halfWidth, belowTheSidewalks},
                                           {halfWidth, belowTheSidewalks},
                                           {halfWidth, shoulder},
                                           {0.f, top},
                                           {-halfWidth, shoulder}},
                               .back = -0.7f},
                .colour = stone});
    addCross(solids, {0.f, 45.03f, 0.f}, 2.5f);
    addRoseWindow(solids, 26.71f, 3.965f);
    addRoseWindow(solids, 40.08f, 1.44f);
    solids.add({.shape = box({0.f, 17.72f, 0.1f}, {2.f * halfWidth, 0.4f, 0.8f}),
                .colour = trim});

    for (auto across: {-5.15f, -3.09f, 3.09f, 5.15f})
        addWindow(solids, {across, 18.2f, 1.5f, 3.f, 0.f, 0.12f, {}, 6});

    auto arch = archHead(12.32f, 26.05f, 10.02f);

    for (auto corner = 1; corner < arch.size(); ++corner)
    {
        auto from = arch[corner - 1];
        auto to = arch[corner];
        solids.add({.shape = Beam {{from.across, from.height, 0.1f},
                                   {to.across, to.height, 0.1f},
                                   0.45f},
                    .colour = trim});
    }

    for (auto side: {-1.f, 1.f})
    {
        constexpr auto pierTop = 35.67f;
        constexpr auto insideThePier = 0.1f;
        auto pier = World::PointXZ {side * 6.8f, 0.15f};

        solids.add({.shape = Beam {{side * halfWidth * (1.f - insideThePier),
                                    std::lerp(shoulder, top, insideThePier),
                                    0.f},
                                   {0.f, top, 0.f},
                                   0.4f},
                    .colour = trim});
        solids.add(Towers::blockBetween(pier, 0.6f, 0.7f, 17.6f, pierTop, stone));
        addPinnacle(solids, {pier.x, pierTop, pier.z}, 0.907f, 8.41f);
    }
}

// Up from Fifth Avenue to the doors. A walker stops at the lowest.
void addFrontSteps(Landmark& landmark)
{
    constexpr auto numSteps = 8;
    constexpr auto tread = 0.35f;
    constexpr auto halfWidth = 20.74f;
    constexpr auto back = 58.32f;
    constexpr auto street = 66.44f;
    constexpr auto lowest = 0.056f;

    auto addStep = [&](float from, float to, float top)
    {
        landmark.solids.add(Towers::blockBetween({0.f, (from + to) * 0.5f},
                                                 2.f * halfWidth,
                                                 to - from,
                                                 belowTheSidewalks,
                                                 top,
                                                 dove));
    };

    for (auto step = 1; step < numSteps; ++step)
    {
        auto front = street - (float) (step - 1) * tread;
        auto share = (float) step / (float) numSteps;
        addStep(front - tread, front, std::lerp(lowest, landing, share));
    }

    addStep(back, street - (float) (numSteps - 1) * tread, landing);
    landmark.streetWalls.add(Towers::block(-halfWidth, back, halfWidth, street));
}
} // namespace

void addFront(Landmark& landmark)
{
    addTowers(landmark);

    auto middle = SolidGroup {.places = {{{0.f, fifthAvenueWall}}}};
    addMiddleWall(middle.solids);
    addPorch(middle.solids, middlePorch);
    landmark.solidGroups.add(std::move(middle));

    auto sides = SolidGroup {.places = {{{-towerAcross, fifthAvenueWall}},
                                        {{towerAcross, fifthAvenueWall}}}};
    addPorch(sides.solids, sidePorch);
    landmark.solidGroups.add(std::move(sides));

    addFrontSteps(landmark);
}
} // namespace blendiny::Landmarks::StPatrick
