#include "Cables.h"

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The brackets are not from there.
namespace
{
constexpr auto onlyNearCables = 0.f;

struct CableSpan
{
    float start = 0.f;
    float end = 0.f;
    int numBays = 0;
    bool hangs = false;
};

// Seen from afar, a pair of cables is one: the outer one, and thicker.
struct CablePair
{
    CablePair(Bridge& bridgeToUse, const CablePlan& planToUse)
        : bridge(bridgeToUse)
        , plan(planToUse)
    {
    }

    float heightAt(float station) const
    {
        auto& ends = bridge.ends;

        if (station >= ends.nearTower && station <= ends.farTower)
        {
            auto middle = (ends.nearTower + ends.farTower) * 0.5f;
            auto share = (station - middle) / (ends.farTower - middle);
            return std::lerp(
                plan.heightAtMidspan, plan.heightAtTowers, share * share);
        }

        auto isNear = station < ends.nearTower;
        auto tower = isNear ? ends.nearTower : ends.farTower;
        auto anchorage = isNear ? ends.nearAnchorage : ends.farAnchorage;
        auto share = (station - tower) / (anchorage - tower);

        return std::lerp(plan.heightAtTowers, plan.heightAtAnchorages, share)
               - plan.sideSag * 4.f * share * (1.f - share);
    }

    void addSpan(const CableSpan& span)
    {
        auto stationAt = [&](int index)
        {
            return std::lerp(
                span.start, span.end, (float) index / (float) span.numBays);
        };

        for (auto index = 0; index < span.numBays; ++index)
        {
            addStretch(stationAt(index), stationAt(index + 1));

            if (span.hangs && index > 0)
                addHangers(stationAt(index), index % 2 == 0);
        }
    }

    void addStretch(float from, float to)
    {
        constexpr auto farDiameter = 1.48f;

        for (auto side: {-1.f, 1.f})
            for (auto offset: {plan.innerOffset, plan.outerOffset})
                bridge.addBar(
                    {.from = bridge.at(side * offset, heightAt(from), from),
                     .to = bridge.at(side * offset, heightAt(to), to),
                     .thickness = plan.diameter,
                     .farThickness =
                         offset == plan.outerOffset ? farDiameter : onlyNearCables,
                     .colour = plan.colour,
                     .isRound = true});
    }

    void addHangers(float station, bool isSeenFromAfar)
    {
        constexpr auto shortest = 0.24f;
        constexpr auto diameter = 0.126f;
        constexpr auto farDiameter = 0.235f;
        constexpr auto bracket = 0.3f;
        constexpr auto bracketEnd = 0.25f;

        auto top = heightAt(station);
        auto foot = bridge.upperRoadAt(station) + plan.hangerRise;

        if (top <= foot + shortest)
            return;

        for (auto side: {-1.f, 1.f})
        {
            for (auto offset: {plan.innerOffset, plan.outerOffset})
            {
                auto stays = isSeenFromAfar && offset == plan.outerOffset;
                bridge.addBar({.from = bridge.at(side * offset, foot, station),
                               .to = bridge.at(side * offset, top, station),
                               .thickness = diameter,
                               .farThickness = stays ? farDiameter : onlyNearCables,
                               .colour = bridge.steel.dark,
                               .isRound = true});
            }

            bridge.addBar(
                {.from = bridge.at(side * plan.bracketStart, foot, station),
                 .to = bridge.at(
                     side * (plan.outerOffset + bracketEnd), foot, station),
                 .thickness = bracket,
                 .farThickness = onlyNearCables,
                 .colour = bridge.steel.dark});
        }
    }

    Bridge& bridge;
    const CablePlan& plan;
};
} // namespace

void addCables(Bridge& bridge, const CablePlan& plan)
{
    auto ends = bridge.ends;
    auto cables = CablePair {bridge, plan};

    cables.addSpan(
        {ends.nearAnchorage, ends.nearTower, plan.sideBays, plan.sideSpansHang});
    cables.addSpan({ends.nearTower, ends.farTower, plan.mainBays, true});
    cables.addSpan(
        {ends.farTower, ends.farAnchorage, plan.sideBays, plan.sideSpansHang});
}
} // namespace blendiny::Bridges
