#include "GrandCentral.h"

#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks::GrandCentral
{
namespace
{
// The sizes and colours are from districts/central.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
using eacp::Maths::Vec3;

constexpr auto wallThickness = 0.84f;

// A wall with three great arches between columns, under an entablature.
struct Front
{
    // The middle of the first arch, then of the second and the third.
    float archAt(int arch) const { return (float) (arch - 1) * archSpacing; }

    float archTop() const { return cap - 1.49f; }
    float springing() const { return archTop() - archRadius; }
    float halfWidth() const { return width * 0.5f; }

    float width = 0.f;
    float archSpacing = 0.f;
    float archRadius = 0.f;
    float foot = 0.f;

    // The top of the columns.
    float cap = 0.f;

    float atticTop = 0.f;
};

constexpr auto southFront = Front {.width = 85.86f,
                                   .archSpacing = 23.7f,
                                   .archRadius = 4.42f,
                                   .foot = terraceTop,
                                   .cap = 27.25f,
                                   .atticTop = 33.79f};

constexpr auto sideFront = Front {.width = 66.81f,
                                  .archSpacing = 16.9f,
                                  .archRadius = 4.22f,
                                  .foot = 6.5f,
                                  .cap = 26.95f,
                                  .atticTop = 33.47f};

// Its solids stand before a wall through their axis.
struct FrontSolids
{
    void add(const Vec3& middle, const Vec3& size, Shapes::SrgbColour colour)
    {
        solids.add({.shape = box(middle, size), .colour = colour});
    }

    void addAll()
    {
        for (auto arch = 0; arch < numArches; ++arch)
        {
            addWallAround(arch);
            addGlass(front.archAt(arch));
            addArchTrim(front.archAt(arch));
        }

        for (auto pier = 0; pier <= numArches; ++pier)
            addPierFoot(pier);

        addEntablature();
    }

    // Up to halfway to the next arches.
    void addWallAround(int arch)
    {
        auto middle = front.archAt(arch);
        auto halfBay = front.archSpacing * 0.5f;
        auto isLast = arch == numArches - 1;

        auto wall =
            Archway {.left = arch == 0 ? -front.halfWidth() : middle - halfBay,
                     .right = isLast ? front.halfWidth() : middle + halfBay,
                     .foot = front.foot,
                     .top = front.cap,
                     .back = -wallThickness,
                     .front = 0.f};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto turn = turnAt(step);
            wall.curve.add({middle + front.archRadius * std::sin(turn),
                            front.springing() + front.archRadius * std::cos(turn)});
        }

        solids.add({.shape = std::move(wall), .colour = stone});
    }

    void addGlass(float middle)
    {
        constexpr auto insideTheWall = 0.1f;
        constexpr auto numBays = 12;
        constexpr auto numRows = 9;

        auto radius = front.archRadius;
        auto height = front.archTop() - front.foot;
        solids.add({.shape = archedPanel({.across = middle,
                                          .foot = front.foot,
                                          .width = 2.f * (radius + insideTheWall),
                                          .height = height + insideTheWall,
                                          .wall = -0.72f,
                                          .proud = 0.18f,
                                          .steps = numSteps}),
                    .colour = glass});

        auto arch =
            Arch {.halfWidth = radius, .top = front.archTop(), .rise = radius};

        for (auto bar = 1; bar < numBays; ++bar)
        {
            auto across = radius * (2.f * (float) bar / (float) numBays - 1.f);
            auto top = arch.heightAt(across);
            add({middle + across, (front.foot + top) * 0.5f, -0.42f},
                {bar % 3 == 0 ? 0.147f : 0.101f, top - front.foot, 0.28f},
                zinc);
        }

        for (auto bar = 1; bar < numRows; ++bar)
        {
            auto up = front.foot + height * (float) bar / (float) numRows;
            auto over = std::max(up - front.springing(), 0.f);
            auto width = 2.f * std::sqrt(radius * radius - over * over);
            add({middle, up, -0.4f}, {width, 0.124f, 0.3f}, zinc);
        }
    }

    // A pale moulding round the opening, with a keystone.
    void addArchTrim(float middle)
    {
        constexpr auto width = 0.41f;
        constexpr auto back = -0.05f;
        constexpr auto proud = 0.235f;

        auto moulding = Sweep {};

        for (auto [up, out]: {std::pair {0.f, back},
                              std::pair {0.f, proud},
                              std::pair {width, proud},
                              std::pair {width, back}})
            moulding.section.add({.upwards = up, .outwards = out});

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto turn = turnAt(step);
            auto up = Vec3 {std::sin(turn), std::cos(turn), 0.f};
            moulding.path.add(
                {.at = Vec3 {middle, front.springing(), 0.f} + up * front.archRadius,
                 .upwards = up,
                 .outwards = {0.f, 0.f, 1.f}});
        }

        solids.add({.shape = std::move(moulding), .colour = pale});

        for (auto side: {-1.f, 1.f})
        {
            auto across = middle + side * (front.archRadius + width * 0.5f);
            auto springing = front.springing();
            add({across, (front.foot + springing) * 0.5f, 0.07f},
                {width, springing - front.foot, 0.24f},
                pale);
            add({across + side * 0.2f, springing, 0.14f},
                {0.82f, 0.3f, 0.42f},
                pale);
        }

        add({middle, front.archTop() + 0.22f, 0.17f}, {0.91f, 0.93f, 0.6f}, granite);
    }

    // Of the wall beside an arch, from the left.
    void addPierFoot(int pier)
    {
        auto left = pier == 0 ? -front.halfWidth()
                              : front.archAt(pier - 1) + front.archRadius;
        auto right = pier == numArches ? front.halfWidth()
                                       : front.archAt(pier) - front.archRadius;
        auto middle = (left + right) * 0.5f;
        auto width = right - left;

        add({middle, front.foot + 1.15f, 0.53f},
            {width - 0.04f, 2.3f, 1.25f},
            stone);

        for (auto up: {0.27f, 0.78f, 2.3f})
            add({middle, front.foot + up, 0.59f},
                {width + 0.06f, 0.19f, 1.51f},
                pale);
    }

    void addEntablature()
    {
        struct Band
        {
            float middle = 0.f;
            float height = 0.f;
            float reach = 0.f;
            Shapes::SrgbColour colour {};
        };

        constexpr auto bands = std::array {Band {0.18f, 0.36f, 2.4f, stone},
                                           Band {0.58f, 0.13f, 2.08f, pale},
                                           Band {2.f, 0.16f, 1.99f, granite},
                                           Band {2.75f, 0.34f, 2.51f, granite},
                                           Band {3.12f, 0.39f, 2.85f, stone},
                                           Band {3.43f, 0.18f, 2.76f, pale},
                                           Band {5.67f, 0.15f, 1.23f, stone},
                                           Band {6.51f, 0.23f, 1.64f, pale}};
        constexpr auto back = -1.68f;
        constexpr auto face = 1.06f;

        add({0.f, (front.cap + front.atticTop) * 0.5f, (back + face) * 0.5f},
            {front.width, front.atticTop - front.cap, face - back},
            stone);

        for (auto& band: bands)
            add({0.f, front.cap + band.middle, (band.reach - 1.4f) * 0.5f},
                {front.width + 0.33f, band.height, band.reach + 1.4f},
                band.colour);

        for (auto side: {-1.f, 1.f})
            add({side * (front.halfWidth() - 4.69f), front.cap + 5.05f, 1.34f},
                {6.58f, 3.34f, 1.34f},
                stone);
    }

    // Between the arches on 42nd Street.
    void addNarrowWindow(float middle)
    {
        addBarredWindow(solids, {middle, 14.6f}, {3.26f, 8.98f}, 5, 4);
        add({middle, 19.31f, 0.14f}, {3.98f, 0.36f, 0.36f}, pale);

        auto addOval = [&](float share, float proud, Shapes::SrgbColour colour)
        {
            constexpr auto numCorners = 24;
            auto oval = Slab {.back = -0.1f, .front = proud};

            for (auto corner = 0; corner < numCorners; ++corner)
            {
                auto turn =
                    eacp::Maths::radians(360.f * (float) corner / numCorners);
                oval.outline.add({middle + share * 1.389f * std::cos(turn),
                                  22.7f + share * 1.974f * std::sin(turn)});
            }

            solids.add({.shape = std::move(oval), .colour = colour});
        };

        addOval(1.14f, 0.12f, pale);
        addOval(1.f, 0.18f, glass);
    }

    // From the top of the arch, for a head that runs from the left to the right.
    static float turnAt(int step)
    {
        return eacp::Maths::radians(180.f * (float) step / (float) numSteps - 90.f);
    }

    static constexpr auto numArches = 3;
    static constexpr auto numSteps = 20;

    Front front {};
    eacp::Vector<Solid> solids {};
};

enum class Shaft
{
    round,
    flat
};

// On a pedestal, around an axis of its own.
eacp::Vector<Solid> columnOf(const Front& front, float radius, Shaft kind)
{
    auto foot = front.foot + 2.76f;
    auto bottom = front.foot + 2.9f;
    auto top = front.cap - 1.13f;
    auto solids = eacp::Vector<Solid> {};

    auto addBlock = [&](float width,
                        float depth,
                        float from,
                        float to,
                        Shapes::SrgbColour colour)
    {
        solids.add(Towers::blockBetween(
            {}, width * radius, depth * radius, from, to, colour));
    };

    addBlock(2.f + 0.52f / radius, 1.84f, front.foot, foot, stone);
    addBlock(2.46f, 2.15f, foot - 0.3f, bottom, pale);

    if (kind == Shaft::flat)
        addBlock(1.86f, 1.61f, bottom, top, pale);
    else
        solids.add({.shape = Lathe {{{bottom, 0.f},
                                     {bottom, 1.19f * radius},
                                     {bottom + 0.3f, 1.15f * radius},
                                     {bottom + 0.6f, radius},
                                     {top, 0.88f * radius},
                                     {top, 0.f}},
                                    16},
                    .colour = pale});

    addBlock(2.f, 1.9f, top, front.cap - 0.36f, granite);
    addBlock(2.42f, 2.22f, front.cap - 0.36f, front.cap, stone);
    return solids;
}

// On both sides of the middle of every wall. The distance is from the wall to the
// columns' axes.
void addColumns(Landmark& landmark,
                const eacp::Vector<Frame>& walls,
                const eacp::Vector<float>& across,
                float distance,
                eacp::Vector<Solid> column)
{
    auto group = SolidGroup {.places = {}, .solids = std::move(column)};

    for (auto& wall: walls)
        for (auto x: across)
            for (auto side: {-1.f, 1.f})
                group.places.add({wall.toWorld({side * x, distance}), wall.turn});

    landmark.solidGroups.add(std::move(group));
}
} // namespace

void addFronts(Landmark& landmark)
{
    constexpr auto columnRadius = 1.04f;
    constexpr auto quarterTurn = std::numbers::pi_v<float> * 0.5f;
    constexpr auto hallMiddle = -10.f;

    auto south = eacp::Vector<Frame> {{{0.12f, southWall}}};
    auto sides = eacp::Vector<Frame> {{{sideWall, hallMiddle}, quarterTurn},
                                      {{-sideWall, hallMiddle}, -quarterTurn}};

    auto southSolids = FrontSolids {.front = southFront};
    southSolids.addAll();

    for (auto side: {-1.f, 1.f})
    {
        southSolids.addNarrowWindow(side * southFront.archSpacing * 0.5f);
        southSolids.add({side * 12.48f, southFront.cap + 5.f, 1.54f},
                        {4.68f, 3.17f, 1.16f},
                        stone);
    }

    auto sideSolids = FrontSolids {.front = sideFront};
    sideSolids.addAll();

    landmark.solidGroups.add({south, std::move(southSolids.solids)});
    landmark.solidGroups.add({sides, std::move(sideSolids.solids)});

    addColumns(landmark,
               south,
               {6.07f, 8.99f, 14.67f, 17.59f, 29.91f},
               1.045f,
               columnOf(southFront, columnRadius, Shaft::round));
    addColumns(landmark,
               south,
               {32.44f},
               0.07f,
               columnOf(southFront, columnRadius, Shaft::flat));
    addColumns(landmark,
               sides,
               {6.22f, 10.68f, 23.12f},
               0.38f,
               columnOf(sideFront, 1.035f, Shaft::flat));
}
} // namespace blendiny::Landmarks::GrandCentral
