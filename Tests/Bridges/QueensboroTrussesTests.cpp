#include "Common.h"

#include <blendiny/Bridges/QueensboroTowers.h>
#include <blendiny/Bridges/QueensboroTrusses.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <limits>
#include <numbers>
#include <variant>

namespace QueensboroTrussesTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Landmarks::ThinBar;

constexpr auto trussOffset = 10.25f;
constexpr auto upperChord = 1.35f;
constexpr auto lowerChord = 1.25f;

// A little more than how far a chord's bars reach beyond their joints.
constexpr auto chordOverlap = 0.055f;

bool isJoint(const Vec3& end, const Vec3& joint)
{
    return length(end - joint) < chordOverlap;
}

const Bridge& queensboro()
{
    return bridges()[1];
}

// The bridge with nothing but its trusses.
const Bridge& bareTrusses()
{
    static const auto bare = []
    {
        auto bridge = queensboro();
        bridge.pieces.clear();
        bridge.cutIntoPieces();
        Bridges::addQueensboroTrusses(bridge);
        return bridge;
    }();
    return bare;
}

const eacp::Vector<ThinBar>& trussBars()
{
    static const auto all = []
    {
        auto bars = eacp::Vector<ThinBar> {};

        for (auto& piece: bareTrusses().pieces)
            for (auto& bar: piece.bars)
                bars.add(bar);

        return bars;
    }();
    return all;
}

eacp::Vector<ThinBar> barsOfThickness(float thickness)
{
    auto bars = eacp::Vector<ThinBar> {};

    for (auto& bar: trussBars())
        if (bar.thickness == thickness)
            bars.add(bar);

    return bars;
}

float distanceToAxis(const Vec3& from, const Vec3& to, const Vec3& point)
{
    auto along = to - from;
    auto share = std::clamp(dot(point - from, along) / dot(along, along), 0.f, 1.f);
    return length(from + along * share - point);
}

bool isInsideAnEndPost(const Vec3& point)
{
    for (auto& piece: bareTrusses().pieces)
        for (auto& solid: piece.solids)
            if (auto* post = std::get_if<Landmarks::Beam>(&solid.shape))
                if (distanceToAxis(post->from, post->to, point)
                    < post->thickness * 0.5f)
                    return true;

    return false;
}

bool isInsideABox(const Bridge& bridge, const Vec3& point)
{
    for (auto& piece: bridge.pieces)
        for (auto& solid: piece.solids)
        {
            auto* slab = std::get_if<Landmarks::Slab>(&solid.shape);

            if (slab == nullptr)
                continue;

            auto [left, right] = std::ranges::minmax(
                slab->outline, {}, &Landmarks::Slab::Corner::across);
            auto [low, high] = std::ranges::minmax(
                slab->outline, {}, &Landmarks::Slab::Corner::height);

            if (point.x > left.across && point.x < right.across
                && point.y > low.height && point.y < high.height
                && point.z > slab->back && point.z < slab->front)
                return true;
        }

    return false;
}

auto tMeets = test("QueensboroTrusses/theUpperChordMeetsEveryTowerInItsHead") = []
{
    constexpr auto chordsBesideATower = 2;

    auto chords = barsOfThickness(upperChord);

    for (auto& tower: Bridges::queensboroTowers(queensboro().ends))
        for (auto side: {-1.f, 1.f})
        {
            auto joint = queensboro().at(
                side * trussOffset, tower.top - 5.14f, tower.station);
            auto numMeeting = std::ranges::count_if(
                chords,
                [&](const ThinBar& chord)
                { return isJoint(chord.from, joint) || isJoint(chord.to, joint); });

            check(numMeeting == chordsBesideATower);
            check(isInsideABox(queensboro(), joint));
        }
};

auto tWhole = test("QueensboroTrusses/theChordsAreUnbrokenBetweenTheAnchorages") = []
{
    auto& ends = queensboro().ends;

    for (auto thickness: {upperChord, lowerChord})
    {
        auto chords = barsOfThickness(thickness);
        auto numLoose = 0;
        auto numAtAnchorages = 0;

        for (auto& chord: chords)
            for (auto& end: {chord.from, chord.to})
            {
                auto numHere = std::ranges::count_if(
                    chords,
                    [&](const ThinBar& other)
                    {
                        return length(other.from - end) < 2.f * chordOverlap
                               || length(other.to - end) < 2.f * chordOverlap;
                    });
                auto station = queensboro().middle - end.z;
                auto isAtAnchorage =
                    std::abs(station - ends.nearAnchorage) < chordOverlap
                    || std::abs(station - ends.farAnchorage) < chordOverlap;

                numAtAnchorages += isAtAnchorage;
                numLoose += numHere != (isAtAnchorage ? 1 : 2);
            }

        check(numLoose == 0);
        check(numAtAnchorages == 4);
    }
};

auto tEnds = test("QueensboroTrusses/everyBarEndsInsideAnotherOrAPost") = []
{
    auto& bars = trussBars();
    auto numLoose = 0;

    for (auto& bar: bars)
        for (auto& end: {bar.from, bar.to})
        {
            auto holds = [&](const ThinBar& other)
            {
                return &other != &bar && other.thickness >= bar.thickness
                       && distanceToAxis(other.from, other.to, end)
                              < other.thickness * 0.5f;
            };

            numLoose += std::ranges::none_of(bars, holds) && !isInsideAnEndPost(end);
        }

    check(numLoose == 0);
};

auto tClear = test("QueensboroTrusses/leaveTheRoadsAndPathsClear") = []
{
    constexpr auto halfRoadway = 9.175f;
    constexpr auto pathStart = 12.5f;
    constexpr auto headroom = 4.8f;
    constexpr auto numSteps = 32;

    auto& bridge = queensboro();
    auto lowestOverRoad = std::numeric_limits<float>::max();
    auto numInTheWay = 0;

    for (auto& bar: trussBars())
        for (auto step = 0; step <= numSteps; ++step)
        {
            auto share = (float) step / (float) numSteps;
            auto point = bar.from + (bar.to - bar.from) * share;
            auto half = bar.thickness * 0.5f;
            auto station = bridge.middle - point.z;
            auto innerEdge = std::abs(point.x) - half;
            auto outerEdge = std::abs(point.x) + half;

            if (innerEdge < halfRoadway)
                lowestOverRoad =
                    std::min(lowestOverRoad,
                             point.y - half * std::numbers::sqrt2_v<float>
                                 - bridge.upperRoadAt(station));

            numInTheWay += outerEdge > pathStart;
        }

    LOG("The trusses leave ", lowestOverRoad, " m above the upper road");
    check(lowestOverRoad > headroom);
    check(numInTheWay == 0);
};

auto tCosts = test("QueensboroTrusses/areMadeOfFewBars") = []
{
    constexpr auto trianglesPerBar = 8;
    constexpr auto bytesPerBar = 36;

    auto numBars = trussBars().size();
    auto numFromAfar = std::ranges::count_if(
        trussBars(),
        [](const ThinBar& bar) { return bar.farThickness.value_or(1.f) > 0.f; });
    auto numSolidTriangles = 0;

    for (auto& piece: bareTrusses().pieces)
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, piece.solids, bareTrusses().frame);
        numSolidTriangles += mesh.indices.size() / 3;
    }

    LOG("The trusses: ",
        numBars,
        " bars, ",
        numFromAfar,
        " of them from afar, ",
        numBars * trianglesPerBar + numSolidTriangles,
        " triangles, ",
        numBars * bytesPerBar / 1000,
        " kB");
    check(numBars > 2000 && numBars < 3000);
    check(numFromAfar < numBars / 2);
};
} // namespace QueensboroTrussesTests
