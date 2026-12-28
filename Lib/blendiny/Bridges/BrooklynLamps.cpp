#include "Brooklyn.h"

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. Boxes stand for the lyre and the globe.
namespace
{
struct BrooklynLampColours
{
    SrgbColour post;
    SrgbColour hood;
};

BrooklynLampColours brooklynLampColoursAt(const Bridge& bridge, float station)
{
    auto isOnSteel = station > bridge.ends.nearAnchorage - 28.f
                     && station < bridge.ends.farAnchorage + 26.f;

    if (isOnSteel)
        return {{0xa6, 0x86, 0x6f}, {0xcf, 0xad, 0x90}};

    return {{0x36, 0x39, 0x35}, {0x55, 0x58, 0x4e}};
}

void addBrooklynLamp(Bridge& bridge, float station, float side)
{
    constexpr auto outsidePromenade = 0.075f;
    constexpr auto post = 0.144f;
    constexpr auto belowFloor = 0.26f;
    constexpr auto postTop = 4.13f;
    constexpr auto onlyNear = 0.f;
    constexpr auto glass = SrgbColour {0xc9, 0xcc, 0xc9};

    auto colours = brooklynLampColoursAt(bridge, station);
    auto offset = side * (brooklynPromenadeHalfWidthAt(station) + outsidePromenade);
    auto floor = brooklynPromenadeAt(bridge, station);

    auto addBox = [&](float height, const Vec3& size, SrgbColour colour)
    {
        bridge.add(station,
                   {Landmarks::box(bridge.at(offset, floor + height, station), size),
                    colour});
    };

    bridge.addBar({.from = bridge.at(offset, floor - belowFloor, station),
                   .to = bridge.at(offset, floor + postTop, station),
                   .thickness = post,
                   .farThickness = onlyNear,
                   .colour = colours.post,
                   .isRound = true});
    addBox(0.5f, {0.28f, 1.44f, 0.28f}, colours.post);
    addBox(4.376f, {0.32f, 0.565f, 0.312f}, glass);
    addBox(4.73f, {0.66f, 0.15f, 0.66f}, colours.post);
    addBox(4.9f, {0.3f, 0.24f, 0.3f}, colours.hood);
}
} // namespace

void addBrooklynLamps(Bridge& bridge)
{
    constexpr auto first = 21.f;
    constexpr auto spacing = 22.08f;
    constexpr auto lastBeforeEnd = 8.f;
    constexpr auto clearOfTowers = 35.f;

    auto numLamps =
        (int) std::ceil((bridge.road.end() - lastBeforeEnd - first) / spacing);

    for (auto index = 0; index < numLamps; ++index)
    {
        auto station = first + spacing * (float) index;

        if (brooklynDistanceToTower(station) >= clearOfTowers)
            addBrooklynLamp(bridge, station, index % 2 == 0 ? 1.f : -1.f);
    }
}
} // namespace blendiny::Bridges
