#include "Brooklyn.h"

#include <array>
#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto onlyNearBrooklynTruss = 0.f;

struct BrooklynTruss
{
    float offset = 0.f;

    // From the road to the middle of the upper chord.
    float rise = 0.f;

    // Of the upper chord.
    float farThickness = 0.f;

    bool hasCrossedDiagonals = false;
};

constexpr auto brooklynTrusses = std::to_array<BrooklynTruss>({
    {.offset = 2.61f, .rise = 4.68f, .farThickness = onlyNearBrooklynTruss},
    {.offset = 12.85f,
     .rise = 4.45f,
     .farThickness = 0.92f,
     .hasCrossedDiagonals = true},
});

struct BrooklynTrussBay
{
    float from = 0.f;
    float to = 0.f;
    bool startsHigh = false;
};

void addBrooklynTrussBay(Bridge& bridge,
                         const BrooklynTruss& truss,
                         float side,
                         const BrooklynTrussBay& bay)
{
    constexpr auto chord = 0.3f;
    constexpr auto vertical = 0.21f;
    constexpr auto diagonal = 0.2f;
    constexpr auto crossedDiagonal = 0.12f;

    // Inside the deck, which hides the lower chord.
    constexpr auto feetBelowRoad = 0.53f;

    // Keeps the faces of the bars out of one plane.
    constexpr auto verticalShift = 0.03f;

    auto& steel = bridge.steel;

    auto at = [&](float station, bool isHigh, float shift = 0.f)
    {
        auto rise = isHigh ? truss.rise : -feetBelowRoad;
        return bridge.at(side * (truss.offset + shift),
                         bridge.road.heightAt(station) + rise,
                         station);
    };

    auto addWeb = [&](Vec3 from, Vec3 to, float thickness, SrgbColour colour)
    {
        bridge.addBar({.from = from,
                       .to = to,
                       .thickness = thickness,
                       .farThickness = onlyNearBrooklynTruss,
                       .colour = colour,
                       .facing = {1.f, 0.f, 0.f}});
    };

    auto [from, to, startsHigh] = bay;

    bridge.addBar({.from = at(from, true),
                   .to = at(to, true),
                   .thickness = chord,
                   .farThickness = truss.farThickness,
                   .colour = steel.plain});

    addWeb(at(from, false, verticalShift),
           at(from, true, verticalShift),
           vertical,
           steel.plain);
    addWeb(at(from, startsHigh), at(to, !startsHigh), diagonal, brooklynBronze);

    if (truss.hasCrossedDiagonals)
        addWeb(
            at(from, !startsHigh), at(to, startsHigh), crossedDiagonal, steel.dark);
}

void addBrooklynFloorBeam(Bridge& bridge, float station)
{
    constexpr auto halfLength = 13.f;
    constexpr auto thickness = 0.25f;
    constexpr auto belowRoad = 1.38f;

    auto height = bridge.road.heightAt(station) - belowRoad;

    bridge.addBar({.from = bridge.at(-halfLength, height, station),
                   .to = bridge.at(halfLength, height, station),
                   .thickness = thickness,
                   .farThickness = onlyNearBrooklynTruss,
                   .colour = bridge.steel.plain});
}

void addBrooklynTrussStretch(Bridge& bridge, float start, float end)
{
    constexpr auto wantedBay = 5.49f;

    auto numBays = (int) std::lround((end - start) / wantedBay);
    auto stationAt = [&](int index)
    { return std::lerp(start, end, (float) index / (float) numBays); };

    for (auto index = 0; index < numBays; ++index)
    {
        auto bay = BrooklynTrussBay {
            stationAt(index), stationAt(index + 1), index % 2 != 0};

        for (auto side: {-1.f, 1.f})
            for (auto& truss: brooklynTrusses)
                addBrooklynTrussBay(bridge, truss, side, bay);

        addBrooklynFloorBeam(bridge, bay.from);
    }
}
} // namespace

void addBrooklynTrusses(Bridge& bridge)
{
    constexpr auto clearOfTowers = 8.f;

    auto [nearAnchorage, nearTower, farTower, farAnchorage] = bridge.ends;

    addBrooklynTrussStretch(bridge, nearAnchorage, nearTower - clearOfTowers);
    addBrooklynTrussStretch(
        bridge, nearTower + clearOfTowers, farTower - clearOfTowers);
    addBrooklynTrussStretch(bridge, farTower + clearOfTowers, farAnchorage);
}
} // namespace blendiny::Bridges
