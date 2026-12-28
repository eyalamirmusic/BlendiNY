#include "Common.h"

#include <blendiny/City/Rods.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <limits>

namespace BridgeCablesTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Landmarks::ThinBar;

constexpr auto hangerThickness = 0.126f;

// Heights above sea level and offsets, from Blendi's districts/bridges.js.
struct SurveyedCables
{
    int bridge = 0;
    float atTowers = 0.f;
    float atMidspan = 0.f;
    float atAnchorages = 0.f;
    std::array<float, 2> offsets;
    float thickness = 0.f;
    int numHangers = 0;
};

const std::array<SurveyedCables, 2>& surveyedCables()
{
    static const auto cables = std::array<SurveyedCables, 2> {
        SurveyedCables {0, 90.638f, 57.34f, 42.7f, {9.53f, 11.38f}, 0.526f, 4 * 64},
        SurveyedCables {
            2, 180.559f, 79.82f, 68.66f, {15.1f, 18.34f}, 0.972f, 4 * 165}};
    return cables;
}

template <typename IsWanted>
eacp::Vector<ThinBar> barsOf(const Bridge& bridge, const IsWanted& isWanted)
{
    auto wanted = eacp::Vector<ThinBar> {};

    for (auto& piece: bridge.pieces)
        for (auto& bar: piece.bars)
            if (isWanted(bar))
                wanted.add(bar);

    return wanted;
}

eacp::Vector<ThinBar> cablesOf(const Bridge& bridge, const SurveyedCables& surveyed)
{
    return barsOf(bridge,
                  [&](const ThinBar& bar)
                  { return bar.isRound && bar.thickness == surveyed.thickness; });
}

eacp::Vector<ThinBar> hangersOf(const Bridge& bridge)
{
    return barsOf(bridge,
                  [](const ThinBar& bar)
                  { return bar.isRound && bar.thickness == hangerThickness; });
}

float distanceToAxis(const ThinBar& bar, const Vec3& point)
{
    auto along = bar.to - bar.from;
    auto share =
        std::clamp(dot(point - bar.from, along) / dot(along, along), 0.f, 1.f);
    return length(bar.from + along * share - point);
}

float distanceToClosest(const eacp::Vector<ThinBar>& bars, const Vec3& point)
{
    auto closest = std::numeric_limits<float>::max();

    for (auto& bar: bars)
        closest = std::min(closest, distanceToAxis(bar, point));

    return closest;
}

auto tEnds = test("BridgeCables/cablesPassOverTheTowersAndEndAtTheAnchorages") = []
{
    constexpr auto tolerance = 0.05f;

    for (auto& surveyed: surveyedCables())
    {
        auto& bridge = bridges()[surveyed.bridge];
        auto cables = cablesOf(bridge, surveyed);
        auto& ends = bridge.ends;
        auto middle = (ends.nearTower + ends.farTower) * 0.5f;
        auto farthest = 0.f;

        auto expectAt = [&](float station, float height)
        {
            for (auto side: {-1.f, 1.f})
                for (auto offset: surveyed.offsets)
                    farthest = std::max(
                        farthest,
                        distanceToClosest(
                            cables, bridge.at(side * offset, height, station)));
        };

        expectAt(ends.nearTower, surveyed.atTowers);
        expectAt(ends.farTower, surveyed.atTowers);
        expectAt(middle, surveyed.atMidspan);
        expectAt(ends.nearAnchorage, surveyed.atAnchorages);
        expectAt(ends.farAnchorage, surveyed.atAnchorages);
        LOG(bridge.name, ": cables are within ", farthest, " m of the towers' tops");
        check(farthest < tolerance);
    }
};

auto tWhole = test("BridgeCables/everyCableIsUnbrokenBetweenTheAnchorages") = []
{
    for (auto& surveyed: surveyedCables())
    {
        auto& bridge = bridges()[surveyed.bridge];
        auto cables = cablesOf(bridge, surveyed);
        auto numLoose = 0;

        for (auto& cable: cables)
        {
            auto isJoined = [&](const Vec3& end)
            {
                return std::ranges::count_if(
                           cables,
                           [&](const ThinBar& other)
                           {
                               return length(other.from - end) < 0.001f
                                      || length(other.to - end) < 0.001f;
                           })
                       == 2;
            };

            numLoose += !isJoined(cable.from);
            numLoose += !isJoined(cable.to);
        }

        check(numLoose == 2 * 4);
    }
};

// Of the bridge's solids at a point, from above. Only for upright sides.
bool isInsideDeck(const Bridge& bridge, const Vec3& point)
{
    auto station = bridge.middle - point.z;
    auto road = bridge.upperRoadAt(station);
    constexpr auto upperDeckHalfWidth = 15.325f;
    constexpr auto upperDeckDepth = 0.92f;

    return std::abs(point.x) < upperDeckHalfWidth && point.y < road
           && point.y > road - upperDeckDepth;
}

auto tHangers = test("BridgeCables/hangersEndOnACableAndOnTheDeckOrTruss") = []
{
    for (auto& surveyed: surveyedCables())
    {
        auto& bridge = bridges()[surveyed.bridge];
        auto cables = cablesOf(bridge, surveyed);
        auto hangers = hangersOf(bridge);
        auto brackets = barsOf(bridge,
                               [](const ThinBar& bar)
                               {
                                   return !bar.isRound && bar.from.y == bar.to.y
                                          && bar.thickness == 0.3f;
                               });
        auto chords = barsOf(bridge,
                             [](const ThinBar& bar)
                             { return !bar.isRound && bar.thickness == 0.77f; });
        auto numLoose = 0;

        for (auto& hanger: hangers)
        {
            auto holder = std::ranges::find_if(
                brackets,
                [&](const ThinBar& bracket)
                { return distanceToAxis(bracket, hanger.from) < 0.01f; });

            numLoose += distanceToClosest(cables, hanger.to) > 0.01f;
            numLoose += holder == brackets.end();

            if (holder == brackets.end())
                continue;

            auto isOnDeck = isInsideDeck(bridge, holder->from);
            auto crossing = bridge.at(holder->from.x < 0.f ? -10.26f : 10.26f,
                                      holder->from.y,
                                      bridge.middle - holder->from.z);
            auto isOnTruss = distanceToClosest(chords, crossing) < 0.385f;
            numLoose += !isOnDeck && !isOnTruss;
        }

        LOG(bridge.name, ": ", hangers.size(), " hangers");
        check(numLoose == 0);
        check(hangers.size() == surveyed.numHangers);
    }
};

auto tRods = test("BridgeCables/rodsAreTheBarsInTheWorld") = []
{
    for (auto& bridge: bridges())
    {
        auto numBars = 0;
        auto numWrong = 0;

        for (auto& piece: bridge.pieces)
        {
            auto reachesFarBeyondThePiece = [&](const Vec3& end)
            {
                // The lawns before the Brooklyn Bridge have railings.
                constexpr auto farthestReach = 50.f;
                auto station = bridge.middle - end.z;
                return station < piece.start - farthestReach
                       || station > piece.end + farthestReach;
            };

            auto rods = City::rodsOf(piece.bars, bridge.frame);
            check(rods.size() == piece.bars.size());
            numBars += rods.size();

            for (auto index = 0; index < rods.size(); ++index)
            {
                auto& rod = rods[index];
                auto& bar = piece.bars[index];
                auto place = placeOn(bridge, {rod.from.x, rod.from.z});
                auto isInPlace =
                    std::abs(place.offset - bar.from.x) < 0.01f
                    && std::abs(place.station - bridge.middle + bar.from.z) < 0.01f
                    && rod.from.y == bar.from.y;
                auto size = length(rod.to - rod.from);
                auto isRigid = std::abs(size - length(bar.to - bar.from)) < 0.01f
                               && std::abs(length(rod.facing) - 1.f) < 0.001f;

                numWrong += !isInPlace || !isRigid || size < 0.05f;
                numWrong += reachesFarBeyondThePiece(bar.from)
                            || reachesFarBeyondThePiece(bar.to);
            }
        }

        LOG(bridge.name, ": ", numBars, " rods");
        check(numWrong == 0);
    }
};
} // namespace BridgeCablesTests
