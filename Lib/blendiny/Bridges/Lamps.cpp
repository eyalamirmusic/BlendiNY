#include "Lamps.h"

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto onlyNearLamps = 0.f;

struct LampPlace
{
    float station = 0.f;
    float offset = 0.f;

    // Of what the post stands on.
    float height = 0.f;

    // The way the arm points across the bridge: 1 or -1.
    float armSide = 0.f;
};

void addLampPost(Bridge& bridge,
                 const LampPlace& lamp,
                 float height,
                 float thickness,
                 SrgbColour colour)
{
    bridge.addBar({.from = bridge.at(lamp.offset, lamp.height, lamp.station),
                   .to = bridge.at(lamp.offset, lamp.height + height, lamp.station),
                   .thickness = thickness,
                   .farThickness = onlyNearLamps,
                   .colour = colour,
                   .facing = {1.f, 0.f, 0.f}});
}

// `reach` is from the post, and the heights are above its foot.
void addLampArm(Bridge& bridge,
                const LampPlace& lamp,
                float from,
                float to,
                float reach,
                float thickness)
{
    bridge.addBar({.from = bridge.at(lamp.offset, lamp.height + from, lamp.station),
                   .to = bridge.at(lamp.offset + lamp.armSide * reach,
                                   lamp.height + to,
                                   lamp.station),
                   .thickness = thickness,
                   .farThickness = onlyNearLamps,
                   .colour = bridge.steel.edge});
}

void addLampBox(Bridge& bridge,
                const LampPlace& lamp,
                float reach,
                float height,
                const Vec3& size,
                SrgbColour colour)
{
    auto middle = bridge.at(
        lamp.offset + lamp.armSide * reach, lamp.height + height, lamp.station);
    bridge.add(lamp.station, {Landmarks::box(middle, size), colour});
}

void addRoadLamp(Bridge& bridge, const LampPlace& lamp)
{
    constexpr auto postHeight = 8.22f;
    constexpr auto post = 0.19f;
    constexpr auto arm = 0.16f;
    constexpr auto headReach = 2.24f;
    constexpr auto glass = SrgbColour {0xff, 0xdd, 0xa4};

    addLampPost(bridge, lamp, postHeight, post, bridge.steel.edge);
    addLampBox(
        bridge, lamp, 0.f, postHeight, {0.23f, 0.06f, 0.23f}, bridge.steel.edge);
    addLampArm(bridge, lamp, 7.3f, 8.51f, 2.31f, arm);
    addLampBox(
        bridge, lamp, headReach, 8.52f, {0.85f, 0.22f, 0.44f}, bridge.steel.dark);
    addLampBox(bridge, lamp, headReach, 8.37f, {0.34f, 0.265f, 0.34f}, glass);
}

void addPathLamp(Bridge& bridge, const LampPlace& lamp, float reach)
{
    constexpr auto armHeight = 3.723f;
    constexpr auto post = 0.117f;
    constexpr auto arm = 0.168f;
    constexpr auto headLength = 0.57f;

    addLampPost(bridge, lamp, armHeight, post, bridge.steel.dark);
    addLampBox(
        bridge, lamp, 0.f, armHeight, {0.19f, 0.19f, 0.19f}, bridge.steel.edge);
    addLampArm(bridge, lamp, armHeight, armHeight, reach, arm);
    addLampBox(bridge,
               lamp,
               reach - headLength * 0.5f + 0.02f,
               armHeight,
               {headLength, 0.19f, 0.19f},
               bridge.steel.dark);
}
} // namespace

void addLamps(Bridge& bridge, const DeckPlan& plan)
{
    constexpr auto pathInset = 0.04f;
    constexpr auto shareOfPath = 0.405f;

    auto stations = bridge.deckStations();
    auto towardsKerb = plan.kerbOffset > plan.pathOffset ? 1.f : -1.f;
    auto pathLampOffset =
        plan.pathOffset + towardsKerb * (plan.pathWidth * 0.5f - pathInset);

    for (auto index = 0; index < stations.size() - 1; ++index)
    {
        auto station = stations[index];

        for (auto side: {-1.f, 1.f})
        {
            if (index % 2 == 1)
                addRoadLamp(bridge,
                            {station,
                             side * plan.kerbOffset,
                             bridge.upperRoadAt(station),
                             -side});

            addPathLamp(bridge,
                        {station,
                         side * pathLampOffset,
                         pathHeightAt(bridge, plan, station),
                         -side * towardsKerb},
                        plan.pathWidth * shareOfPath);
        }
    }
}
} // namespace blendiny::Bridges
