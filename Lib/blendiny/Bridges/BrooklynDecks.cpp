#include "Brooklyn.h"
#include "BrooklynRamps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <span>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js and brooklynApproach.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto brooklynAsphalt = SrgbColour {0x60, 0x5f, 0x5e};
constexpr auto brooklynDeckSide = SrgbColour {0x60, 0x4f, 0x43};
constexpr auto brooklynKerb = SrgbColour {0x92, 0x8d, 0x80};
constexpr auto brooklynCycleLane = SrgbColour {0x42, 0x65, 0x5b};
constexpr auto brooklynWood = SrgbColour {0x93, 0x8b, 0x7f};
constexpr auto brooklynConcrete = SrgbColour {0xaa, 0xa2, 0x96};

constexpr auto brooklynThinnestDeck = 0.556f;
constexpr auto brooklynThinDeck = 0.656f;
constexpr auto brooklynThickDeck = 1.436f;
constexpr auto brooklynThickening = 116.f;

constexpr auto brooklynPromenadeDepth = 0.34f;
constexpr auto brooklynFirstWallEnd = 141.f;
constexpr auto brooklynLastWallStart = 1714.f;

struct BrooklynKnot
{
    float station = 0.f;
    float value = 0.f;
};

// Straight between the knots, and level beyond them.
float brooklynValueAt(std::span<const BrooklynKnot> knots, float station)
{
    auto next = std::ranges::upper_bound(knots, station, {}, &BrooklynKnot::station);

    if (next == knots.begin())
        return knots.front().value;

    if (next == knots.end())
        return knots.back().value;

    auto from = *std::prev(next);
    auto share = (station - from.station) / (next->station - from.station);
    return std::lerp(from.value, next->value, share);
}

constexpr auto brooklynMidSpan =
    (brooklynEnds.nearTower + brooklynEnds.farTower) * 0.5f;

constexpr auto brooklynPromenadeWidths = std::to_array<BrooklynKnot>({
    {42.f, 2.65f},
    {70.f, 2.53f},
    {brooklynEnds.nearAnchorage - 28.f, 2.53f},
    {brooklynEnds.nearAnchorage - 12.f, 1.74f},
    {brooklynEnds.nearAnchorage + 12.f, 1.74f},
    {brooklynEnds.nearAnchorage + 38.f, 2.34f},
    {brooklynEnds.nearTower - 129.f, 2.34f},
    {brooklynEnds.nearTower - 89.f, 1.91f},
    {brooklynEnds.nearTower - 34.f, 1.91f},
    {brooklynEnds.nearTower - 21.f, 6.55f},
    {brooklynEnds.nearTower + 21.f, 6.55f},
    {brooklynEnds.nearTower + 34.f, 1.91f},
    {brooklynEnds.nearTower + 89.f, 1.91f},
    {brooklynEnds.nearTower + 129.f, 2.34f},
    {brooklynMidSpan - 38.f, 2.34f},
    {brooklynMidSpan - 12.f, 1.74f},
    {brooklynMidSpan + 12.f, 1.74f},
    {brooklynMidSpan + 38.f, 2.34f},
    {brooklynEnds.farTower - 129.f, 2.34f},
    {brooklynEnds.farTower - 89.f, 1.91f},
    {brooklynEnds.farTower - 34.f, 1.91f},
    {brooklynEnds.farTower - 21.f, 6.55f},
    {brooklynEnds.farTower + 21.f, 6.55f},
    {brooklynEnds.farTower + 34.f, 1.91f},
    {brooklynEnds.farTower + 89.f, 1.91f},
    {brooklynEnds.farTower + 129.f, 2.34f},
    {brooklynEnds.farAnchorage - 38.f, 2.34f},
    {brooklynEnds.farAnchorage - 12.f, 1.74f},
    {brooklynEnds.farAnchorage + 12.f, 1.74f},
    {brooklynEnds.farAnchorage + 26.f, 2.53f},
});

constexpr auto brooklynPromenadeRises = std::to_array<BrooklynKnot>({
    {brooklynPromenadeStart, 0.033f},
    {42.f, 0.8875f},
    {brooklynFirstWallEnd, 3.55f},
    {brooklynEnds.nearTower - 83.f, 3.55f},
    {brooklynEnds.nearTower - 33.f, 5.23f},
    {brooklynEnds.nearTower + 33.f, 5.23f},
    {brooklynEnds.nearTower + 83.f, 3.55f},
    {brooklynEnds.farTower - 83.f, 3.55f},
    {brooklynEnds.farTower - 33.f, 5.23f},
    {brooklynEnds.farTower + 33.f, 5.23f},
    {brooklynEnds.farTower + 83.f, 3.55f},
    {brooklynLastWallStart, 3.55f},
    {1833.f, 0.f},
});

// Trucks pass below where it is thinnest.
constexpr auto brooklynThinDeckDepths = std::to_array<BrooklynKnot>({
    {74.f, brooklynThinDeck},
    {86.f, brooklynThinnestDeck},
    {93.f, brooklynThinnestDeck},
    {105.f, brooklynThinDeck},
});

struct BrooklynStrip
{
    float from = 0.f;
    float to = 0.f;
    float depth = 0.f;
    SrgbColour top;
    SrgbColour side;
    SrgbColour underside;
};

eacp::Vector<float> brooklynStationsBetween(const Bridge& bridge,
                                            float from,
                                            float to,
                                            std::span<const float> knots = {})
{
    constexpr auto shortestStep = 0.1f;

    auto stations = eacp::Vector<float> {from, to};

    auto addInside = [&](float wanted)
    {
        auto isNear = [&](float station)
        { return std::abs(station - wanted) < shortestStep; };

        if (wanted > from && wanted < to && std::ranges::none_of(stations, isNear))
            stations.add(wanted);
    };

    for (auto station: bridge.deckStations())
        addInside(station);

    for (auto knot: knots)
        addInside(knot);

    std::ranges::sort(stations);
    return stations;
}

// `heightAt` and `edgesAt` give its top and its sides at a station.
template <typename HeightAt, typename EdgesAt>
void addBrooklynStrip(Bridge& bridge,
                      const BrooklynStrip& strip,
                      const eacp::Vector<float>& stations,
                      const HeightAt& heightAt,
                      const EdgesAt& edgesAt)
{
    for (auto& piece: bridge.pieces)
    {
        auto isFirst = &piece == &bridge.pieces.front();
        auto deck = Landmarks::Deck {
            .depth = strip.depth, .top = strip.top, .underside = strip.underside};

        for (auto station: stations)
            if ((isFirst || station >= piece.start) && station <= piece.end)
            {
                auto [left, right] = edgesAt(station);
                deck.path.add(
                    {bridge.at(0.f, heightAt(station), station), left, right});
            }

        if (deck.path.size() > 1)
            piece.solids.add({std::move(deck), strip.side});
    }
}

struct BrooklynBar
{
    float from = 0.f;
    float to = 0.f;
    float offset = 0.f;
    float width = 0.f;

    // Above the road.
    float height = 0.f;

    SrgbColour colour = brooklynKerb;
};

void addBrooklynBar(Bridge& bridge, const BrooklynBar& bar)
{
    auto half = bar.width * 0.5f;

    addBrooklynStrip(
        bridge,
        {bar.from, bar.to, bar.height, bar.colour, bar.colour, bar.colour},
        brooklynStationsBetween(bridge, bar.from, bar.to),
        [&](float station) { return bridge.road.heightAt(station) + bar.height; },
        [&](float) { return BrooklynEdges {bar.offset - half, bar.offset + half}; });
}

struct BrooklynStretch
{
    float from = 0.f;
    float to = 0.f;
    BrooklynEdges edges;
};

constexpr auto brooklynStretches = std::to_array<BrooklynStretch>({
    {42.f, 54.f, {-2.791f, 6.493f}},
    {54.f, 112.f, {-9.458f, 6.493f}},
    {112.f, 143.f, {-13.05f, 6.493f}},
    {143.f, brooklynMainRoadStart, {-13.05f, 9.394f}},
    {brooklynMainRoadStart, 1833.f, {-13.05f, 13.05f}},
});

void addBrooklynStretch(Bridge& bridge, const BrooklynStretch& stretch)
{
    auto [from, to, edges] = stretch;
    auto isMain = from >= brooklynMainRoadStart;
    auto stations = brooklynStationsBetween(bridge, from, to);
    auto road = [&](float station) { return bridge.road.heightAt(station); };

    addBrooklynStrip(bridge,
                     {from,
                      to,
                      isMain ? brooklynThickDeck : brooklynThinnestDeck,
                      brooklynAsphalt,
                      brooklynDeckSide,
                      brooklynDeckSide},
                     stations,
                     road,
                     [&](float) { return edges; });

    auto kerbWidth = isMain ? 0.69f : 0.5f;
    auto kerbInset = isMain ? 0.54f : 0.25f;
    auto kerbHeight = isMain ? 0.707f : 0.57f;

    addBrooklynBar(bridge,
                   {from, to, edges.right - kerbInset, kerbWidth, kerbHeight});

    if (from >= brooklynStretches[1].from)
        addBrooklynBar(bridge,
                       {from, to, edges.left + kerbInset, kerbWidth, kerbHeight});
}

// Before the main road, from the thinnest deck down to brooklynRoadDepthAt().
void addBrooklynThickening(Bridge& bridge)
{
    constexpr auto overlap = 0.01f;

    auto topAt = [&](float station)
    { return bridge.road.heightAt(station) - brooklynThinnestDeck + overlap; };

    auto bottomAt = [&](float station)
    { return bridge.road.heightAt(station) - brooklynRoadDepthAt(station); };

    auto isThinnestAt = [](float station)
    { return brooklynRoadDepthAt(station) <= brooklynThinnestDeck; };

    auto knots = eacp::Vector<float> {brooklynThickening};

    for (auto& knot: brooklynThinDeckDepths)
        knots.add(knot.station);

    for (auto& [stretchFrom, stretchTo, edges]: brooklynStretches)
    {
        if (stretchFrom >= brooklynMainRoadStart)
            continue;

        auto stations =
            brooklynStationsBetween(bridge, stretchFrom, stretchTo, knots);

        for (auto index = 1; index < stations.size(); ++index)
        {
            auto from = stations[index - 1];
            auto to = stations[index];

            if (!isThinnestAt(from) || !isThinnestAt(to))
                addBrooklynBlock(
                    bridge, {from, to, edges, brooklynDeckSide}, topAt, bottomAt);
        }
    }
}

// Solid below the road and the promenade where they leave the ground.
void addBrooklynAbutment(Bridge& bridge)
{
    constexpr auto foundation = 9.f;
    constexpr auto overlap = 0.01f;
    constexpr auto firstStep = 13.f;
    constexpr auto wallWidth = 5.02f;

    auto start = bridge.road.start();
    auto undersideAt = [&](float station)
    { return bridge.road.heightAt(station) - brooklynRoadDepthAt(station); };

    for (auto& [stretchFrom, stretchTo, edges]: brooklynStretches)
    {
        if (stretchFrom >= brooklynAbutmentEnd)
            break;

        auto end = std::min(stretchTo, brooklynAbutmentEnd);
        auto stations = brooklynStationsBetween(bridge, stretchFrom, end);

        for (auto index = 1; index < stations.size(); ++index)
            addBrooklynBlock(
                bridge,
                {stations[index - 1], stations[index], edges, brooklynConcrete},
                [&](float station) { return undersideAt(station) + overlap; },
                [](float) { return foundation; });

        auto middle = (stretchFrom + end) * 0.5f;
        bridge.footprints.add({middle,
                               (edges.left + edges.right) * 0.5f,
                               end - stretchFrom,
                               edges.right - edges.left,
                               bridge.road.heightAt(middle)});
    }

    bridge.footprints.add({(firstStep + start) * 0.5f,
                           0.f,
                           start - firstStep,
                           wallWidth,
                           brooklynPromenadeAt(bridge, firstStep)});
}

void addBrooklynPromenadeStretch(
    Bridge& bridge, float from, float to, SrgbColour top, SrgbColour side)
{
    addBrooklynStrip(
        bridge,
        {from, to, brooklynPromenadeDepth, top, side, bridge.steel.dark},
        brooklynPromenadeStations(bridge, from, to),
        [&](float station) { return brooklynPromenadeAt(bridge, station); },
        [&](float station)
        {
            auto half = brooklynPromenadeHalfWidthAt(station);
            return BrooklynEdges {-half, half};
        });
}

// Solid between the promenade and what is below it, at both ends of the bridge.
void addBrooklynPromenadeWalls(Bridge& bridge)
{
    constexpr auto halfWidth = 2.51f;
    constexpr auto intoRoad = 0.12f;
    constexpr auto intoPromenade = 0.02f;
    constexpr auto foundation = 9.f;

    auto start = bridge.road.start();

    auto topAt = [&](float station)
    {
        return brooklynPromenadeAt(bridge, station) - brooklynPromenadeDepth
               + intoPromenade;
    };

    auto addWall = [&](float from, float to, const auto& bottomAt)
    {
        auto stations = brooklynPromenadeStations(bridge, from, to);

        for (auto index = 1; index < stations.size(); ++index)
            addBrooklynBlock(bridge,
                             {stations[index - 1],
                              stations[index],
                              {-halfWidth, halfWidth},
                              brooklynConcrete},
                             topAt,
                             bottomAt);
    };

    auto inTheRoad = [&](float station)
    { return bridge.road.heightAt(station) - intoRoad; };

    addWall(brooklynPromenadeStart, start, [](float) { return foundation; });
    addWall(start, brooklynFirstWallEnd, inTheRoad);
    addWall(brooklynLastWallStart, bridge.road.end(), inTheRoad);
}

void addBrooklynPromenadeFrames(Bridge& bridge)
{
    constexpr auto spacing = 10.98f;
    constexpr auto width = 3.64f;
    constexpr auto thickness = 0.22f;
    constexpr auto shareOfRise = 0.96f;
    constexpr auto clearOfTowers = 38.f;

    auto nearAnchorage = bridge.ends.nearAnchorage;
    auto first = (int) std::ceil((brooklynFirstWallEnd - nearAnchorage) / spacing);
    auto last = (int) std::floor((brooklynLastWallStart - nearAnchorage) / spacing);

    for (auto index = first; index <= last; ++index)
    {
        auto station = nearAnchorage + spacing * (float) index;

        if (brooklynDistanceToTower(station) <= clearOfTowers)
            continue;

        auto road = bridge.road.heightAt(station);
        auto height = (brooklynPromenadeAt(bridge, station) - road) * shareOfRise;

        bridge.add(station,
                   {Landmarks::box(bridge.at(0.f, road + height * 0.5f, station),
                                   {width, height, thickness}),
                    brooklynBronze});
    }
}
} // namespace

BrooklynEdges brooklynRoadEdgesAt(float station)
{
    auto isBefore = [&](const BrooklynStretch& stretch)
    { return stretch.to <= station; };
    auto stretch = std::ranges::find_if_not(brooklynStretches, isBefore);

    return stretch == brooklynStretches.end() ? brooklynStretches.back().edges
                                              : stretch->edges;
}

float brooklynRoadDepthAt(float station)
{
    auto share = std::clamp((station - brooklynThickening)
                                / (brooklynMainRoadStart - brooklynThickening),
                            0.f,
                            1.f);
    auto eased = share * share * (3.f - 2.f * share);
    auto thinDepth = brooklynValueAt(brooklynThinDeckDepths, station);
    return std::lerp(thinDepth, brooklynThickDeck, eased);
}

float brooklynPromenadeAt(const Bridge& bridge, float station)
{
    auto& road = bridge.road;
    auto rise = brooklynValueAt(brooklynPromenadeRises, station);

    if (station >= brooklynMainRoadStart)
        return road.heightAt(station) + rise;

    auto straightRoad = std::to_array<BrooklynKnot>(
        {{road.start(), road.heightAt(road.start())},
         {brooklynMainRoadStart, road.heightAt(brooklynMainRoadStart)}});
    return brooklynValueAt(straightRoad, station) + rise;
}

float brooklynPromenadeHalfWidthAt(float station)
{
    return brooklynValueAt(brooklynPromenadeWidths, station);
}

eacp::Vector<float>
    brooklynPromenadeStations(const Bridge& bridge, float from, float to)
{
    auto knots = eacp::Vector<float> {};

    for (auto& knot: brooklynPromenadeWidths)
        knots.add(knot.station);

    for (auto& knot: brooklynPromenadeRises)
        knots.add(knot.station);

    return brooklynStationsBetween(bridge, from, to, knots);
}

float brooklynDistanceToTower(float station)
{
    return std::min(std::abs(station - brooklynEnds.nearTower),
                    std::abs(station - brooklynEnds.farTower));
}

void addBrooklynRoadway(Bridge& bridge)
{
    constexpr auto innerKerb = 3.01f;
    constexpr auto innerKerbWidth = 0.45f;
    constexpr auto innerKerbHeight = 0.446f;

    auto start = bridge.road.start();
    auto end = bridge.road.end();
    auto cycleStart = brooklynStretches[1].from;

    for (auto& stretch: brooklynStretches)
        addBrooklynStretch(bridge, stretch);

    addBrooklynThickening(bridge);
    addBrooklynAbutment(bridge);
    addBrooklynBar(bridge, {start, end, innerKerb, innerKerbWidth, innerKerbHeight});
    addBrooklynBar(bridge,
                   {cycleStart, end, -innerKerb, innerKerbWidth, innerKerbHeight});
    addBrooklynBar(bridge,
                   {cycleStart, end, -4.49f, 2.56f, 0.055f, brooklynCycleLane});
    addBrooklynBar(bridge, {cycleStart, end, -6.01f, 0.37f, 0.354f});
}

void addBrooklynPromenade(Bridge& bridge)
{
    auto woodStart = bridge.ends.nearAnchorage - 28.f;
    auto woodEnd = bridge.ends.farAnchorage + 26.f;
    auto& red = bridge.steel.plain;

    addBrooklynPromenadeStretch(bridge,
                                brooklynPromenadeStart,
                                brooklynFirstWallEnd,
                                brooklynConcrete,
                                brooklynConcrete);
    addBrooklynPromenadeStretch(
        bridge, brooklynFirstWallEnd, woodStart, brooklynConcrete, red);
    addBrooklynPromenadeStretch(bridge, woodStart, woodEnd, brooklynWood, red);
    addBrooklynPromenadeStretch(
        bridge, woodEnd, brooklynLastWallStart, brooklynConcrete, red);
    addBrooklynPromenadeStretch(bridge,
                                brooklynLastWallStart,
                                bridge.road.end(),
                                brooklynConcrete,
                                brooklynConcrete);

    addBrooklynPromenadeWalls(bridge);
    addBrooklynPromenadeFrames(bridge);
}
} // namespace blendiny::Bridges
