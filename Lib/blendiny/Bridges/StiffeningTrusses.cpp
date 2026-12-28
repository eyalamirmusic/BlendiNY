#include "StiffeningTrusses.h"

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
// A place where the webs of a truss meet its chords.
struct TrussJoint
{
    float station = 0.f;
    float low = 0.f;
    float high = 0.f;
};

eacp::Vector<TrussJoint> trussJointsOf(const Bridge& bridge, const TrussPlan& plan)
{
    constexpr auto lowerChordBelowRoad = 0.52f;

    auto numBays = (int) std::ceil((plan.end - plan.start) / plan.longestBay);
    auto joints = eacp::Vector<TrussJoint> {};

    for (auto index = 0; index <= numBays; ++index)
    {
        auto share = (float) index / (float) numBays;
        auto station = std::lerp(plan.start, plan.end, share);
        auto road = bridge.road.heightAt(station);

        joints.add({station,
                    road - lowerChordBelowRoad,
                    road + plan.rise * bridge.separationAt(station)});
    }

    return joints;
}
} // namespace

void addStiffeningTrusses(Bridge& bridge, const TrussPlan& plan)
{
    constexpr auto chord = 0.77f;
    constexpr auto vertical = 0.35f;
    constexpr auto crossedDiagonal = 0.32f;
    constexpr auto strut = 0.52f;
    constexpr auto onlyNearby = 0.f;

    // Outwards from the diagonals, so that no two faces are in one plane.
    constexpr auto verticalShift = 0.057f;
    constexpr auto crossedShift = 0.129f;

    constexpr auto across = Vec3 {1.f, 0.f, 0.f};

    auto& steel = bridge.steel;
    auto joints = trussJointsOf(bridge, plan);

    for (auto index = 0; index < joints.size(); ++index)
    {
        auto& joint = joints[index];

        if (plan.isAboveTheRoad)
            bridge.addBar(
                {.from = bridge.at(-plan.offset, joint.high, joint.station),
                 .to = bridge.at(plan.offset, joint.high, joint.station),
                 .thickness = strut,
                 .farThickness = onlyNearby,
                 .colour = steel.plain});

        for (auto side: {-1.f, 1.f})
        {
            auto at = [&](const TrussJoint& place, bool isHigh, float shift = 0.f)
            {
                return bridge.at(side * (plan.offset + shift),
                                 isHigh ? place.high : place.low,
                                 place.station);
            };

            bridge.addBar({.from = at(joint, false, verticalShift),
                           .to = at(joint, true, verticalShift),
                           .thickness = vertical,
                           .farThickness = onlyNearby,
                           .colour = steel.plain,
                           .facing = across});

            if (index + 1 == joints.size())
                continue;

            auto& next = joints[index + 1];
            auto startsHigh = index % 2 == 0;

            bridge.addBar({.from = at(joint, startsHigh),
                           .to = at(next, !startsHigh),
                           .thickness = plan.diagonal,
                           .colour = steel.plain,
                           .facing = across});

            if (!plan.isAboveTheRoad)
                continue;

            bridge.addBar({.from = at(joint, !startsHigh, crossedShift),
                           .to = at(next, startsHigh, crossedShift),
                           .thickness = crossedDiagonal,
                           .farThickness = onlyNearby,
                           .colour = steel.edge,
                           .facing = across});

            bridge.addBar({.from = at(joint, true),
                           .to = at(next, true),
                           .thickness = chord,
                           .colour = steel.edge});
        }
    }
}
} // namespace blendiny::Bridges
