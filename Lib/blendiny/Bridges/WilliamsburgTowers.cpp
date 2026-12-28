#include "WilliamsburgTowers.h"

#include "Supports.h"

#include <array>
#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto williamsburgSides = std::array {-1.f, 1.f};

// Where the panels of a tower's legs meet, from the pier up.
constexpr auto williamsburgJoints = std::array {7.f, 23.f, 39.f, 55.f, 70.f, 88.2f};

// Between these two joints the roadway passes through.
constexpr auto williamsburgRoadPanel = 2;

// One of the four legs of a tower.
struct WilliamsburgLeg
{
    Vec3 jointAt(const Bridge& bridge, int joint) const
    {
        constexpr auto jointsBelowRoad = 2;
        auto offset = joint < jointsBelowRoad ? 12.8f : 10.7f;
        auto spread = 9.72f - 1.09f * (float) joint;

        return bridge.at(side * offset,
                         williamsburgJoints[(std::size_t) joint],
                         tower + end * spread);
    }

    WilliamsburgLeg acrossTheBridge() const { return {tower, -side, end}; }
    WilliamsburgLeg alongTheBridge() const { return {tower, side, -end}; }

    float tower = 0.f;

    // Each -1 or 1: across the bridge, and along it.
    float side = 1.f;
    float end = 1.f;
};

void addWilliamsburgLeg(Bridge& bridge, const WilliamsburgLeg& leg)
{
    constexpr auto half = 0.815f;

    auto column = Landmarks::Sweep {.section = {{-half, -half, {}},
                                                {-half, half, {}},
                                                {half, half, {}},
                                                {half, -half, {}}}};

    for (auto joint = 0; joint < (int) williamsburgJoints.size(); ++joint)
        column.path.add(
            {leg.jointAt(bridge, joint), {0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}});

    bridge.add(leg.tower, {std::move(column), bridge.steel.plain});
}

void addWilliamsburgBracing(Bridge& bridge, const WilliamsburgLeg& leg)
{
    constexpr auto alongThickness = 0.78f;
    constexpr auto acrossThickness = 0.9f;
    constexpr auto strutThickness = 0.88f;

    auto addBar =
        [&](const Vec3& from, const Vec3& to, float thickness, SrgbColour colour)
    { bridge.add(leg.tower, {Landmarks::Beam {from, to, thickness}, colour}); };

    auto across = leg.acrossTheBridge();
    auto along = leg.alongTheBridge();

    for (auto panel = 0; panel + 1 < (int) williamsburgJoints.size(); ++panel)
    {
        auto foot = leg.jointAt(bridge, panel);
        auto head = panel + 1;
        addBar(foot, along.jointAt(bridge, head), alongThickness, bridge.steel.edge);

        if (panel == williamsburgRoadPanel)
            continue;

        addBar(
            foot, across.jointAt(bridge, head), acrossThickness, bridge.steel.edge);

        if (leg.side > 0.f)
            addBar(leg.jointAt(bridge, head),
                   across.jointAt(bridge, head),
                   strutThickness,
                   bridge.steel.plain);
    }
}

void addWilliamsburgTowerTop(Bridge& bridge, float tower)
{
    constexpr auto girder = SrgbColour {0x77, 0x94, 0x8a};
    constexpr auto girderCap = SrgbColour {0x52, 0x6b, 0x63};
    constexpr auto saddleCover = SrgbColour {0x72, 0x91, 0x89};
    constexpr auto saddleRidge = SrgbColour {0x53, 0x78, 0x6f};
    constexpr auto saddleOffset = 10.7f;

    auto addBlock =
        [&](float offset, float height, const Vec3& size, SrgbColour colour)
    {
        bridge.add(tower,
                   {Landmarks::box(bridge.at(offset, height, tower), size), colour});
    };

    for (auto side: williamsburgSides)
    {
        auto offset = side * saddleOffset;
        addBlock(offset, 89.13f, {5.11f, 3.94f, 10.98f}, bridge.steel.plain);
        addBlock(offset, 92.04f, {5.8f, 2.55f, 11.78f}, saddleCover);
        addBlock(offset, 93.96f, {4.32f, 1.28f, 9.04f}, saddleRidge);
    }

    addBlock(0.f, 89.8f, {24.f, 3.66f, 9.29f}, girder);
    addBlock(0.f, 92.17f, {26.8f, 1.08f, 10.01f}, girderCap);
}

void addWilliamsburgTower(Bridge& bridge, float tower, const World::Terrain& terrain)
{
    addPier(bridge, tower, {22.1f, 39.5f, 7.32f}, terrain);

    for (auto side: williamsburgSides)
        for (auto end: williamsburgSides)
        {
            addWilliamsburgLeg(bridge, {tower, side, end});
            addWilliamsburgBracing(bridge, {tower, side, end});
        }

    addWilliamsburgTowerTop(bridge, tower);
}

// Two pairs of legs that lean together towards the deck. The foot is below the ground
// and the water.
void addWilliamsburgSideBent(Bridge& bridge, float station)
{
    constexpr auto legOffset = 10.12f;
    constexpr auto legThickness = 1.03f;
    constexpr auto braceThickness = 0.59f;
    constexpr auto spreadAtSeaLevel = 5.4f;
    constexpr auto spreadAtHead = 3.f;
    constexpr auto foot = -4.f;
    constexpr auto numPanels = 4;

    auto head = bridge.road.heightAt(station) - 1.f;

    for (auto side: williamsburgSides)
    {
        auto offset = side * legOffset;

        auto onLeg = [&](float end, float height)
        {
            auto spread = std::lerp(spreadAtSeaLevel, spreadAtHead, height / head);
            return bridge.at(offset, height, station + end * spread);
        };

        for (auto end: williamsburgSides)
        {
            bridge.add(
                station,
                {Landmarks::Beam {onLeg(end, foot), onLeg(end, head), legThickness},
                 bridge.steel.plain});

            for (auto panel = 0; panel < numPanels; ++panel)
            {
                auto from = head * (float) panel / (float) numPanels;
                auto to = head * (float) (panel + 1) / (float) numPanels;
                bridge.add(station,
                           {Landmarks::Beam {
                                onLeg(end, from), onLeg(-end, to), braceThickness},
                            bridge.steel.plain});
            }
        }

        bridge.footprints.add({station,
                               offset,
                               spreadAtSeaLevel * 2.f + legThickness,
                               legThickness,
                               head});
    }
}

void addWilliamsburgSideSpan(Bridge& bridge, float start, float end)
{
    for (auto share: {0.25f, 0.5f, 0.75f})
        addWilliamsburgSideBent(bridge, std::lerp(start, end, share));
}
} // namespace

void addWilliamsburgTowers(Bridge& bridge, const World::Terrain& terrain)
{
    auto& ends = bridge.ends;

    for (auto tower: {ends.nearTower, ends.farTower})
        addWilliamsburgTower(bridge, tower, terrain);

    addWilliamsburgSideSpan(bridge, ends.nearAnchorage, ends.nearTower);
    addWilliamsburgSideSpan(bridge, ends.farTower, ends.farAnchorage);
}
} // namespace blendiny::Bridges
