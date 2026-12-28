#include "QueensboroTrusses.h"

#include "QueensboroTowers.h"

#include <cmath>
#include <optional>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The posts at the anchorages are thicker than there,
// to close the chords' ends.
namespace
{
constexpr auto queensboroTrussOffset = 10.25f;

// Where the webs of a truss meet its chords.
struct QueensboroJoint
{
    float middle() const { return (low + high) * 0.5f; }

    float station = 0.f;
    float low = 0.f;
    float high = 0.f;
};

// Between two towers, or a tower and an anchorage.
struct QueensboroSpan
{
    struct End
    {
        float station = 0.f;

        // Of the upper chord. An anchorage has none.
        std::optional<float> chordAtTower;
    };

    // 1 at a tower, down to 0 halfway to the next one or at an anchorage.
    float nearnessToTower(float share) const
    {
        if (!start.chordAtTower)
            return share;

        if (!end.chordAtTower)
            return 1.f - share;

        return std::abs(share * 2.f - 1.f);
    }

    float chordAtClosestTower(float share) const
    {
        auto& closest = share < 0.5f ? start : end;
        auto& other = share < 0.5f ? end : start;
        return closest.chordAtTower ? *closest.chordAtTower : *other.chordAtTower;
    }

    QueensboroJoint jointAt(const Bridge& bridge, float share) const
    {
        constexpr auto lowerChordBelowRoad = 2.35f;
        constexpr auto curve = 1.68f;

        auto station = std::lerp(start.station, end.station, share);
        auto road = bridge.road.heightAt(station);

        return {station,
                road - lowerChordBelowRoad,
                std::lerp(road + lowestRise,
                          chordAtClosestTower(share),
                          std::pow(nearnessToTower(share), curve))};
    }

    eacp::Vector<QueensboroJoint> joints(const Bridge& bridge) const
    {
        constexpr auto longestBay = 7.7f;

        auto numBays = (int) std::ceil((end.station - start.station) / longestBay);
        auto all = eacp::Vector<QueensboroJoint> {};

        for (auto index = 0; index <= numBays; ++index)
            all.add(jointAt(bridge, (float) index / (float) numBays));

        return all;
    }

    End start;
    End end;

    // From the lower road to the upper chord, where that is lowest.
    float lowestRise = 12.3f;
};

eacp::Vector<QueensboroSpan> queensboroSpans(const Bridge::Ends& ends)
{
    constexpr auto chordBelowTop = 5.14f;
    constexpr auto islandRise = 25.f;
    constexpr auto islandSpan = 2;

    auto spans = eacp::Vector<QueensboroSpan> {};
    auto from = QueensboroSpan::End {ends.nearAnchorage, {}};

    for (auto& tower: queensboroTowers(ends))
    {
        auto to = QueensboroSpan::End {tower.station, tower.top - chordBelowTop};
        spans.add({from, to});
        from = to;
    }

    spans.add({from, {ends.farAnchorage, {}}});
    spans[islandSpan].lowestRise = islandRise;
    return spans;
}

class QueensboroTrussBuilder
{
public:
    explicit QueensboroTrussBuilder(Bridge& bridgeToUse)
        : bridge(bridgeToUse)
        , steel(bridgeToUse.steel)
    {
    }

    void addSpan(const QueensboroSpan& span)
    {
        auto joints = span.joints(bridge);

        for (auto index = 0; index + 1 < joints.size(); ++index)
        {
            auto& joint = joints[index];
            auto& next = joints[index + 1];

            addTopBracing(joint, next);

            for (auto side: {-1.f, 1.f})
                addBay(side, joint, next, index % 2 == 0);

            if (index > 0 || span.start.chordAtTower)
                addVerticals(joint);
        }

        for (auto& joint: joints)
            if (&joint != &joints.back() || !span.end.chordAtTower)
                addStrut(joint);

        if (!span.start.chordAtTower)
            addEndPosts(joints.front());

        if (!span.end.chordAtTower)
            addEndPosts(joints.back());
    }

private:
    static constexpr auto onlyNearby = 0.f;
    static constexpr auto across = Vec3 {1.f, 0.f, 0.f};

    // `outwards` is from the truss's middle, away from the road.
    Vec3 at(float side,
            const QueensboroJoint& joint,
            float height,
            float outwards = 0.f) const
    {
        return bridge.at(
            side * (queensboroTrussOffset + outwards), height, joint.station);
    }

    // The shifts keep any two faces out of one plane.
    void addBay(float side,
                const QueensboroJoint& joint,
                const QueensboroJoint& next,
                bool climbs)
    {
        constexpr auto upperChord = 1.35f;
        constexpr auto upperChordFromAfar = 2.3f;
        constexpr auto lowerChord = 1.25f;
        constexpr auto diagonal = 0.94f;
        constexpr auto middleChord = 0.38f;
        constexpr auto middleChordShift = 0.168f;
        constexpr auto subDiagonal = 0.36f;
        constexpr auto subDiagonalShift = -0.03f;

        addChord({.from = at(side, joint, joint.high),
                  .to = at(side, next, next.high),
                  .thickness = upperChord,
                  .farThickness = upperChordFromAfar,
                  .colour = steel.edge});

        addChord({.from = at(side, joint, joint.low),
                  .to = at(side, next, next.low),
                  .thickness = lowerChord,
                  .colour = steel.dark});

        bridge.addBar({.from = at(side, joint, climbs ? joint.low : joint.high),
                       .to = at(side, next, climbs ? next.high : next.low),
                       .thickness = diagonal,
                       .colour = steel.plain,
                       .facing = across});

        addChord({.from = at(side, joint, joint.middle(), middleChordShift),
                  .to = at(side, next, next.middle(), middleChordShift),
                  .thickness = middleChord,
                  .farThickness = onlyNearby,
                  .colour = steel.edge});

        bridge.addBar(
            {.from =
                 at(side, joint, climbs ? joint.high : joint.low, subDiagonalShift),
             .to = at(side, next, next.middle(), subDiagonalShift),
             .thickness = subDiagonal,
             .farThickness = onlyNearby,
             .colour = steel.plain,
             .facing = across});

        bridge.addBar({.from = at(side, joint, joint.middle()),
                       .to = at(side, next, climbs ? next.low : next.high),
                       .thickness = subDiagonal,
                       .farThickness = onlyNearby,
                       .colour = steel.plain,
                       .facing = across});
    }

    // Longer than its bay, to close the gap on the outside of a chord's bend.
    void addChord(ThinBar bar)
    {
        constexpr auto overlap = 0.05f;

        auto extra = eacp::Maths::normalize(bar.to - bar.from) * overlap;
        bar.from = bar.from - extra;
        bar.to = bar.to + extra;
        bridge.addBar(bar);
    }

    void addVerticals(const QueensboroJoint& joint)
    {
        constexpr auto vertical = 0.54f;
        constexpr auto shift = -0.161f;

        for (auto side: {-1.f, 1.f})
            bridge.addBar({.from = at(side, joint, joint.low, shift),
                           .to = at(side, joint, joint.high, shift),
                           .thickness = vertical,
                           .farThickness = onlyNearby,
                           .colour = steel.plain,
                           .facing = across});
    }

    void addStrut(const QueensboroJoint& joint)
    {
        constexpr auto strut = 0.87f;

        bridge.addBar({.from = at(-1.f, joint, joint.high),
                       .to = at(1.f, joint, joint.high),
                       .thickness = strut,
                       .colour = steel.plain});
    }

    // Crossed over the road, one bar above the other.
    void addTopBracing(const QueensboroJoint& joint, const QueensboroJoint& next)
    {
        constexpr auto brace = 0.51f;
        constexpr auto lift = 0.03f;

        for (auto side: {-1.f, 1.f})
            bridge.addBar({.from = at(side, joint, joint.high + side * lift),
                           .to = at(-side, next, next.high + side * lift),
                           .thickness = brace,
                           .farThickness = onlyNearby,
                           .colour = steel.plain});
    }

    void addEndPosts(const QueensboroJoint& joint)
    {
        constexpr auto post = 1.5f;

        for (auto side: {-1.f, 1.f})
            bridge.add(joint.station,
                       {Landmarks::Beam {at(side, joint, joint.low),
                                         at(side, joint, joint.high + post * 0.5f),
                                         post},
                        steel.edge});
    }

    Bridge& bridge;
    SteelColours steel;
};
} // namespace

void addQueensboroTrusses(Bridge& bridge)
{
    auto builder = QueensboroTrussBuilder {bridge};

    for (auto& span: queensboroSpans(bridge.ends))
        builder.addSpan(span);
}
} // namespace blendiny::Bridges
