#include "Brooklyn.h"

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The middle rail stands for its screens.
namespace
{
constexpr auto onlyNearBrooklynRails = 0.f;

struct BrooklynRailColours
{
    SrgbColour handrail;
    SrgbColour rail;
    SrgbColour post;
};

BrooklynRailColours brooklynRailColoursAt(const Bridge& bridge, float station)
{
    constexpr auto ironEnd = 114.f;

    if (station < ironEnd)
        return {{0x3d, 0x40, 0x3b}, {0x24, 0x2c, 0x29}, {0x24, 0x29, 0x26}};

    return {bridge.steel.edge, brooklynBronze, bridge.steel.plain};
}

void addBrooklynRailStretch(Bridge& bridge, float side, float from, float to)
{
    constexpr auto handrailHeight = 1.17f;
    constexpr auto handrail = 0.12f;
    constexpr auto middleHeight = 0.63f;
    constexpr auto middleRail = 0.05f;
    constexpr auto lowerHeight = 0.09f;
    constexpr auto lowerRail = 0.13f;
    constexpr auto post = 0.1f;
    constexpr auto postBelowFloor = 0.22f;
    constexpr auto longestPostStep = 2.8f;

    auto colours = brooklynRailColoursAt(bridge, from);

    auto edgeAt = [&](float station)
    {
        return bridge.at(side * brooklynPromenadeHalfWidthAt(station),
                         brooklynPromenadeAt(bridge, station),
                         station);
    };

    auto start = edgeAt(from);
    auto end = edgeAt(to);

    auto addRail = [&](float height, float thickness, SrgbColour colour)
    {
        auto up = Vec3 {0.f, height, 0.f};
        bridge.addBar({.from = start + up,
                       .to = end + up,
                       .thickness = thickness,
                       .farThickness = onlyNearBrooklynRails,
                       .colour = colour});
    };

    addRail(handrailHeight, handrail, colours.handrail);
    addRail(middleHeight, middleRail, colours.rail);
    addRail(lowerHeight, lowerRail, colours.rail);

    auto numPosts = (int) std::ceil((to - from) / longestPostStep);

    for (auto index = 0; index < numPosts; ++index)
    {
        auto foot = start + (end - start) * ((float) index / (float) numPosts);
        bridge.addBar({.from = foot - Vec3 {0.f, postBelowFloor, 0.f},
                       .to = foot + Vec3 {0.f, handrailHeight, 0.f},
                       .thickness = post,
                       .farThickness = onlyNearBrooklynRails,
                       .colour = colours.post,
                       .facing = {1.f, 0.f, 0.f}});
    }
}
} // namespace

void addBrooklynRails(Bridge& bridge)
{
    auto stations =
        brooklynPromenadeStations(bridge, brooklynPromenadeStart, bridge.road.end());

    for (auto index = 1; index < stations.size(); ++index)
        for (auto side: {-1.f, 1.f})
            addBrooklynRailStretch(
                bridge, side, stations[index - 1], stations[index]);
}
} // namespace blendiny::Bridges
