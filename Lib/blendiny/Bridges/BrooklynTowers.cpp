#include "Brooklyn.h"

#include <blendiny/Landmarks/TierStack.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto brooklynTowerSides = std::array {-1.f, 1.f};

constexpr auto brooklynTowerGranite = SrgbColour {0xa2, 0x9d, 0x93};
constexpr auto brooklynTowerBand = SrgbColour {0xc6, 0xb3, 0x9a};
constexpr auto brooklynTowerKeystone = SrgbColour {0xba, 0xa4, 0x8e};

// Three shafts of granite on one base, and two pointed arches between them. The base
// is widest in the river.
class BrooklynTower
{
public:
    BrooklynTower(Bridge& bridgeToUse, float stationToUse)
        : bridge(bridgeToUse)
        , station(stationToUse)
        , road(bridge.road.heightAt(station))
    {
    }

    void add()
    {
        addBase();
        addCentreShaft();

        for (auto side: brooklynTowerSides)
        {
            addCutwaters(side);
            addOuterShaft(side);
            addArch(side);
        }

        addHead();
        addSaddles();
        addFlag();
    }

private:
    static constexpr auto shaftTop = 79.94f;
    static constexpr auto halfLength = 4.55f;
    static constexpr auto springing = 61.48f;
    static constexpr auto archTip = 73.34f;
    static constexpr auto archHalfWidth = 5.15f;
    static constexpr auto archOffset = 7.85f;
    static constexpr auto outerShaftOffset = 15.02f;
    static constexpr auto outerSide = 17.04f;
    static constexpr auto cap = 83.93f;

    // Metres across and along the bridge.
    struct Plan
    {
        float width = 0.f;
        float length = 0.f;
    };

    // `along` is from the tower's middle, and the size across, up and along.
    void addBlock(
        float offset, float height, float along, const Vec3& size, SrgbColour colour)
    {
        bridge.add(station,
                   {Landmarks::box(bridge.at(offset, height, station + along), size),
                    colour});
    }

    void addTaper(float offset,
                  float along,
                  float bottom,
                  float top,
                  const Plan& lower,
                  const Plan& upper)
    {
        auto middle =
            World::PointXZ {offset, bridge.at(0.f, 0.f, station + along).z};
        auto ringOf = [&](const Plan& plan)
        { return Landmarks::Towers::centredBlock(middle, plan.width, plan.length); };

        bridge.add(station,
                   {Landmarks::Frustum {bottom, top, ringOf(lower), ringOf(upper)},
                    brooklynTowerGranite});
    }

    void addBase()
    {
        constexpr auto foot = -4.f;
        constexpr auto footTop = 2.575f;
        constexpr auto baseTop = 35.58f;
        constexpr auto length = 16.36f;

        addBlock(0.f,
                 (foot + footTop) * 0.5f,
                 0.f,
                 {39.f, footTop - foot, length},
                 brooklynTowerGranite);
        addTaper(0.f, 0.f, 2.5f, baseTop, {38.8f, 16.2f}, {34.f, 10.65f});
        addBlock(0.f, road - 1.33f, 0.f, {34.5f, 1.65f, 11.f}, brooklynTowerGranite);
        addBlock(0.f, road - 0.46f, 0.f, {34.85f, 0.3f, 11.31f}, brooklynTowerBand);

        bridge.footprints.add({station,
                               0.f,
                               length,
                               2.f * (cutwaterOffset + cutwaterRadius),
                               baseTop});
    }

    static constexpr auto cutwaterOffset = 19.7f;
    static constexpr auto cutwaterRadius = 2.33f;

    // The rounded ends of the base, up and down the river.
    void addCutwaters(float side)
    {
        constexpr auto foot = -4.f;
        constexpr auto top = 2.58f;
        constexpr auto numCorners = 8;

        for (auto end: brooklynTowerSides)
        {
            auto middle =
                bridge.at(side * cutwaterOffset, 0.f, station + end * 2.87f);
            auto ring = World::Ring {};

            for (auto corner = 0; corner < numCorners; ++corner)
            {
                auto turn = eacp::Maths::radians(360.f * ((float) corner + 0.5f)
                                                 / (float) numCorners);
                ring.add({middle.x + cutwaterRadius * std::cos(turn),
                          middle.z + cutwaterRadius * std::sin(turn)});
            }

            ring = Landmarks::Towers::wound(std::move(ring));
            bridge.add(
                station,
                {Landmarks::Frustum {foot, top, ring, ring}, brooklynTowerGranite});
        }

        addBlock(side * 19.8f,
                 (foot + 2.545f) * 0.5f,
                 0.f,
                 {3.59f, 2.545f - foot, 6.03f},
                 brooklynTowerGranite);
        addBlock(
            side * 17.4f, 2.75f, 0.f, {4.51f, 0.51f, 15.18f}, brooklynTowerBand);
    }

    // What stands out from the wall beside the promenade.
    void addCentreShaft()
    {
        constexpr auto middleOfUpperPart = (springing + shaftTop) * 0.5f;

        addBlock(
            0.f, road + 1.651f, 0.f, {5.57f, 4.072f, 10.88f}, brooklynTowerGranite);
        addBlock(
            0.f, road + 3.687f, 0.f, {5.63f, 0.221f, 11.068f}, brooklynTowerBand);
        addTaper(0.f,
                 0.f,
                 road + 3.72f,
                 road + 10.881f,
                 {4.273f, 11.027f},
                 {3.091f, 10.649f});
        addBlock(
            0.f, springing - 0.27f, 0.f, {5.79f, 0.6f, 10.08f}, brooklynTowerBand);

        for (auto end: brooklynTowerSides)
        {
            addBlock(0.f,
                     road + 12.f,
                     end * 4.88f,
                     {3.096f, 23.15f, 0.806f},
                     brooklynTowerGranite);
            addBlock(0.f,
                     middleOfUpperPart,
                     end * 4.79f,
                     {2.99f, shaftTop - springing, 0.72f},
                     brooklynTowerGranite);
            addBlock(0.f,
                     73.965f,
                     end * 5.065f,
                     {2.601f, 0.898f, 0.27f},
                     brooklynTowerKeystone);
        }
    }

    void addOuterShaft(float side)
    {
        constexpr auto middleOfUpperPart = (springing + shaftTop) * 0.5f;
        constexpr auto width = 2.f * (outerSide - outerShaftOffset);
        auto offset = side * outerShaftOffset;

        addTaper(offset,
                 0.f,
                 road - 0.38f,
                 springing,
                 {width, 10.45f},
                 {width, 2.f * halfLength});
        addBlock(
            offset, road + 0.5f, 0.f, {4.22f, 1.77f, 10.69f}, brooklynTowerGranite);
        addBlock(
            offset, road + 1.43f, 0.f, {4.45f, 0.24f, 10.87f}, brooklynTowerBand);
        addBlock(offset,
                 springing - 0.39f,
                 0.f,
                 {4.24f, 0.6f, 9.74f},
                 brooklynTowerGranite);
        addBlock(
            offset, springing - 0.04f, 0.f, {4.49f, 0.2f, 9.86f}, brooklynTowerBand);

        for (auto end: brooklynTowerSides)
        {
            addTaper(offset,
                     end * 4.56f,
                     road + 1.48f,
                     springing - 0.65f,
                     {3.18f, 1.82f},
                     {2.77f, 0.88f});
            addBlock(offset,
                     middleOfUpperPart,
                     end * 4.62f,
                     {2.73f, shaftTop - springing, 0.53f},
                     brooklynTowerGranite);
        }
    }

    static constexpr auto numArchSteps = 16;

    // Each half is part of a circle, upright at the springing. `half` is -1 for the
    // left one, `step` counts from the springing, and `beyond` is in metres outwards
    // from the opening.
    static Landmarks::Slab::Corner
        onArch(float middle, float half, int step, float beyond = 0.f)
    {
        constexpr auto rise = archTip - springing;
        constexpr auto radius =
            (archHalfWidth * archHalfWidth + rise * rise) / (2.f * archHalfWidth);

        auto turn = std::asin(rise / radius) * (float) step / (float) numArchSteps;
        auto reach = radius + beyond;
        return {middle + half * (archHalfWidth - radius + reach * std::cos(turn)),
                springing + reach * std::sin(turn)};
    }

    // The half of the wall that has this arch, from the deck up to the head.
    void addArch(float side)
    {
        auto middle = side * archOffset;
        auto along = bridge.at(0.f, 0.f, station).z;

        auto wall = Landmarks::Archway {.left = std::min(0.f, side * outerSide),
                                        .right = std::max(0.f, side * outerSide),
                                        .foot = road - 0.45f,
                                        .top = shaftTop,
                                        .back = along - halfLength,
                                        .front = along + halfLength};

        for (auto step = 0; step <= numArchSteps; ++step)
            wall.curve.add(onArch(middle, -1.f, step));

        for (auto step = numArchSteps - 1; step >= 0; --step)
            wall.curve.add(onArch(middle, 1.f, step));

        bridge.add(station, {std::move(wall), brooklynTowerGranite});

        for (auto end: brooklynTowerSides)
        {
            for (auto half: brooklynTowerSides)
                for (auto step = 0; step < numArchSteps; ++step)
                    addArchStone(middle, half, step, end);

            addKeystone(middle, end);
        }
    }

    // On the wall's face towards `end`.
    void addPlate(eacp::Vector<Landmarks::Slab::Corner> outline,
                  float end,
                  float proud,
                  SrgbColour colour)
    {
        auto along = bridge.at(0.f, 0.f, station).z;
        auto inner = along + end * halfLength;
        auto outer = along + end * (halfLength + proud);

        bridge.add(station,
                   {Landmarks::Slab {std::move(outline),
                                     std::min(inner, outer),
                                     std::max(inner, outer)},
                    colour});
    }

    void addArchStone(float middle, float half, int step, float end)
    {
        constexpr auto width = 0.74f;
        constexpr auto colours = std::array {SrgbColour {0xb8, 0xa3, 0x8a},
                                             SrgbColour {0xd1, 0xbe, 0xa3},
                                             SrgbColour {0xc2, 0xad, 0x8d}};

        auto outline = eacp::Vector<Landmarks::Slab::Corner> {
            onArch(middle, half, step),
            onArch(middle, half, step, width),
            onArch(middle, half, step + 1, width),
            onArch(middle, half, step + 1)};

        if (half < 0.f)
            std::ranges::reverse(outline);

        auto isLast = step + 1 == numArchSteps;
        addPlate(std::move(outline),
                 end,
                 isLast ? 0.36f : 0.225f,
                 colours[(std::size_t) step % colours.size()]);
    }

    // Closes the wedge that the two halves leave above the tip.
    void addKeystone(float middle, float end)
    {
        constexpr auto halfWidth = 0.624f;
        constexpr auto shoulder = archTip + 0.4f;
        constexpr auto top = 74.787f;

        addPlate({{middle, archTip},
                  {middle + halfWidth, shoulder},
                  {middle + halfWidth, top},
                  {middle - halfWidth, top},
                  {middle - halfWidth, shoulder}},
                 end,
                 0.6875f,
                 brooklynTowerKeystone);
    }

    void addHead()
    {
        constexpr auto blockOffset = 14.78f;
        constexpr auto courseColour = SrgbColour {0xab, 0x92, 0x75};

        addBlock(0.f, 80.15f, 0.f, {34.35f, 0.46f, 9.77f}, brooklynTowerBand);
        addBlock(0.f, 81.48f, 0.f, {33.91f, 2.29f, 9.38f}, brooklynTowerGranite);
        addBlock(0.f, 82.78f, 0.f, {34.55f, 0.42f, 9.87f}, brooklynTowerBand);
        addBlock(0.f, 83.19f, 0.f, {34.09f, 0.42f, 9.44f}, brooklynTowerGranite);

        for (auto end: brooklynTowerSides)
            addBlock(0.f, 79.56f, end * 4.62f, {33.75f, 0.29f, 0.46f}, courseColour);

        for (auto offset: {-blockOffset, 0.f, blockOffset})
        {
            addBlock(
                offset, 83.51f, 0.f, {4.36f, 0.74f, 9.88f}, brooklynTowerGranite);
            addBlock(
                offset, cap - 0.08f, 0.f, {4.62f, 0.16f, 10.07f}, brooklynTowerBand);

            for (auto end: brooklynTowerSides)
                addBlock(offset,
                         81.34f,
                         end * 4.83f,
                         {3.06f, 2.03f, 0.52f},
                         brooklynTowerGranite);
        }
    }

    // They reach down to the head, around the tops of the cables.
    void addSaddles()
    {
        constexpr auto bottom = 83.35f;
        constexpr auto top = 84.024f;
        constexpr auto coverColour = SrgbColour {0x80, 0x6e, 0x5b};

        for (auto side: brooklynTowerSides)
            for (auto offset: {side * 2.16f, side * 14.36f})
            {
                addBlock(offset,
                         (bottom + top) * 0.5f,
                         0.f,
                         {0.853f, top - bottom, 7.66f},
                         bridge.steel.dark);
                addBlock(
                    offset, 84.105f, 0.f, {0.667f, 0.252f, 5.977f}, coverColour);
            }
    }

    void addFlag()
    {
        constexpr auto poleTop = 92.88f;
        constexpr auto poleColour = SrgbColour {0xe0, 0xd5, 0xbd};
        constexpr auto red = SrgbColour {0xad, 0x1b, 0x31};
        constexpr auto white = SrgbColour {0xf4, 0xf1, 0xe7};
        constexpr auto blue = SrgbColour {0x28, 0x39, 0x58};
        constexpr auto flagTop = 92.56f;
        constexpr auto numStripes = 7;
        constexpr auto stripeHeight = 0.32f;

        bridge.addBar({.from = bridge.at(0.f, cap - 0.1f, station),
                       .to = bridge.at(0.f, poleTop - 0.1f, station),
                       .thickness = 0.2f,
                       .colour = poleColour,
                       .isRound = true});
        addBlock(0.f, poleTop - 0.13f, 0.f, {0.26f, 0.26f, 0.26f}, poleColour);

        for (auto stripe = 0; stripe < numStripes; ++stripe)
        {
            auto top = flagTop - stripeHeight * (float) stripe;
            addCloth(
                4.1f, top - stripeHeight, top, 0.05f, stripe % 2 == 0 ? red : white);
        }

        addCloth(1.65f, flagTop - 1.2f, flagTop, 0.07f, blue);
    }

    // Hangs from the pole, and sags away from it.
    void addCloth(
        float width, float bottom, float top, float thickness, SrgbColour colour)
    {
        constexpr auto sagPerMetre = 0.24f / 4.1f;

        auto along = bridge.at(0.f, 0.f, station).z;
        auto sag = sagPerMetre * width;

        bridge.add(station,
                   {Landmarks::Slab {{{0.f, bottom},
                                      {width, bottom - sag},
                                      {width, top - sag},
                                      {0.f, top}},
                                     along - thickness * 0.5f,
                                     along + thickness * 0.5f},
                    colour});
    }

    Bridge& bridge;
    float station = 0.f;
    float road = 0.f;
};
} // namespace

void addBrooklynTowers(Bridge& bridge)
{
    for (auto station: {bridge.ends.nearTower, bridge.ends.farTower})
        BrooklynTower {bridge, station}.add();
}
} // namespace blendiny::Bridges
