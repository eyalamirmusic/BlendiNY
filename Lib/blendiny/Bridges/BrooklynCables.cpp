#include "Brooklyn.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. Hangers and stays end a little deeper inside the
// deck and the towers than there.
namespace
{
constexpr auto onlyNearBrooklynCables = 0.f;

// One of two on each side. The outer ones are what is seen from afar.
struct BrooklynCable
{
    // Of what hangs from it, and of the stays beside it.
    SrgbColour wireColour() const
    {
        return isInner ? SrgbColour {0x98, 0x78, 0x64}
                       : SrgbColour {0x66, 0x59, 0x4d};
    }

    float side = 0.f;
    bool isInner = false;
};

constexpr auto brooklynCables = std::to_array<BrooklynCable>(
    {{-1.f, true}, {-1.f, false}, {1.f, true}, {1.f, false}});

float brooklynCableHeightAt(const Bridge::Ends& ends, float station)
{
    constexpr auto atMidspan = 44.47f;
    constexpr auto atTowers = 83.36f;
    constexpr auto atAnchorages = 28.82f;
    constexpr auto sideSag = 41.f;

    auto [nearAnchorage, nearTower, farTower, farAnchorage] = ends;

    if (station >= nearTower && station <= farTower)
    {
        auto middle = (nearTower + farTower) * 0.5f;
        auto share = (station - middle) / (farTower - middle);
        return std::lerp(atMidspan, atTowers, share * share);
    }

    auto fromAnchorage =
        station < nearTower ? station - nearAnchorage : farAnchorage - station;
    auto share = fromAnchorage / (nearTower - nearAnchorage);
    return std::lerp(atAnchorages, atTowers, share)
           - sideSag * share * (1.f - share);
}

// From the axis.
float brooklynCableOffsetAt(float station, bool isInner)
{
    auto toTower = brooklynDistanceToTower(station);

    if (isInner)
        return std::lerp(
            2.16f, 2.54f, std::clamp((toTower - 7.f) / 118.f, 0.f, 1.f));

    return std::lerp(14.36f, 12.83f, std::min(toTower / 182.f, 1.f));
}

Vec3 brooklynCablePlaceAt(const Bridge& bridge,
                          const BrooklynCable& cable,
                          float station)
{
    return bridge.at(cable.side * brooklynCableOffsetAt(station, cable.isInner),
                     brooklynCableHeightAt(bridge.ends, station),
                     station);
}

void addBrooklynHanger(Bridge& bridge,
                       const BrooklynCable& cable,
                       float station,
                       bool isSeenFromAfar)
{
    constexpr auto thickness = 0.064f;
    constexpr auto farThickness = 0.13f;
    constexpr auto footBelowRoad = 0.05f;

    auto footOffset = cable.isInner ? 2.64f : 12.85f;
    auto staysFar = isSeenFromAfar && !cable.isInner;

    bridge.addBar({.from = bridge.at(cable.side * footOffset,
                                     bridge.road.heightAt(station) - footBelowRoad,
                                     station),
                   .to = brooklynCablePlaceAt(bridge, cable, station),
                   .thickness = thickness,
                   .farThickness = staysFar ? farThickness : onlyNearBrooklynCables,
                   .colour = cable.wireColour(),
                   .isRound = true});
}

// The bays are the distances between hangers. Their number has to be even.
void addBrooklynCableSpan(Bridge& bridge, float start, float end, int numBays)
{
    constexpr auto baysPerStretch = 2;
    constexpr auto diameter = 0.4f;
    constexpr auto farDiameter = 1.12f;
    constexpr auto outerColour = SrgbColour {0x99, 0x86, 0x72};
    constexpr auto innerColour = SrgbColour {0xa9, 0x90, 0x7f};

    auto stationAt = [&](int index)
    { return std::lerp(start, end, (float) index / (float) numBays); };

    for (auto& cable: brooklynCables)
    {
        auto clearOfTowers = cable.isInner ? 34.f : 7.f;

        for (auto index = 0; index < numBays; index += baysPerStretch)
            bridge.addBar(
                {.from = brooklynCablePlaceAt(bridge, cable, stationAt(index)),
                 .to = brooklynCablePlaceAt(
                     bridge, cable, stationAt(index + baysPerStretch)),
                 .thickness = diameter,
                 .farThickness =
                     cable.isInner ? onlyNearBrooklynCables : farDiameter,
                 .colour = cable.isInner ? innerColour : outerColour,
                 .isRound = true});

        for (auto index = 0; index <= numBays; ++index)
            if (brooklynDistanceToTower(stationAt(index)) >= clearOfTowers)
                addBrooklynHanger(bridge, cable, stationAt(index), index % 2 == 0);
    }
}

// Boxes on the road, in which the cables end.
void addBrooklynCableHousings(Bridge& bridge, float anchorage)
{
    constexpr auto halfLength = 5.15f;
    constexpr auto halfWidth = 0.62f;
    constexpr auto height = 2.05f;
    constexpr auto intoRoad = 0.07f;
    constexpr auto colour = SrgbColour {0x76, 0x50, 0x3d};

    auto topAt = [&](float station)
    { return bridge.road.heightAt(station) + height; };

    auto bottomAt = [&](float station)
    { return bridge.road.heightAt(station) - intoRoad; };

    for (auto& cable: brooklynCables)
    {
        auto offset = cable.side * (cable.isInner ? 2.489f : 12.84f);
        auto sides = BrooklynEdges {offset - halfWidth, offset + halfWidth};

        for (auto from: {anchorage - halfLength, anchorage})
            addBrooklynBlock(
                bridge, {from, from + halfLength, sides, colour}, topAt, bottomAt);
    }
}

struct BrooklynStay
{
    float tower = 0.f;

    // 1 away from Manhattan, -1 towards it.
    float direction = 0.f;

    // In its fan, from 0 for the shortest to 1.
    float share = 0.f;

    float farThickness = 0.f;
};

void addBrooklynStay(Bridge& bridge,
                     const BrooklynCable& cable,
                     const BrooklynStay& stay)
{
    constexpr auto thickness = 0.084f;
    constexpr auto longestReach = 183.f;
    constexpr auto towerFace = 4.79f;
    constexpr auto intoTower = 0.39f;
    constexpr auto lowestTop = 77.57f;
    constexpr auto riseOfTops = 3.11f;
    constexpr auto footAboveRoad = 0.41f;
    constexpr auto endBelowRoad = 0.1f;

    auto shortestReach = cable.isInner ? 35.f : 20.f;
    auto footOffset = cable.side * (cable.isInner ? 2.59f : 12.89f);
    auto topOffset = cable.side * (cable.isInner ? 1.84f : 14.68f);

    auto footStation =
        stay.tower
        + stay.direction * std::lerp(shortestReach, longestReach, stay.share);
    auto topStation = stay.tower + stay.direction * towerFace;
    auto topAboveRoad =
        lowestTop + riseOfTops * stay.share - bridge.road.heightAt(topStation);

    auto foot = bridge.at(
        footOffset, bridge.road.heightAt(footStation) + footAboveRoad, footStation);
    auto top = bridge.at(
        topOffset, bridge.road.heightAt(topStation) + topAboveRoad, topStation);
    auto upwards = top - foot;
    auto intoDeck = (footAboveRoad + endBelowRoad) / (topAboveRoad - footAboveRoad);

    bridge.addBar({.from = foot - upwards * intoDeck,
                   .to = top + upwards * (intoTower / std::abs(upwards.z)),
                   .thickness = thickness,
                   .farThickness = stay.farThickness,
                   .colour = cable.wireColour(),
                   .isRound = true});
}

// The shortest one of the original's inner fans is missing, since it would go
// through the wide part of the promenade around the tower.
void addBrooklynStayFan(Bridge& bridge,
                        const BrooklynCable& cable,
                        float tower,
                        float direction)
{
    constexpr auto numStays = 25;
    constexpr auto farEvery = 4;
    constexpr auto farThickness = 0.27f;

    for (auto index = cable.isInner ? 1 : 0; index < numStays; ++index)
    {
        auto staysFar = !cable.isInner && index % farEvery == 0;
        addBrooklynStay(bridge,
                        cable,
                        {tower,
                         direction,
                         (float) index / (float) (numStays - 1),
                         staysFar ? farThickness : onlyNearBrooklynCables});
    }
}
} // namespace

void addBrooklynCables(Bridge& bridge)
{
    constexpr auto mainBays = 176;
    constexpr auto sideBays = 102;

    auto [nearAnchorage, nearTower, farTower, farAnchorage] = bridge.ends;

    addBrooklynCableSpan(bridge, nearAnchorage, nearTower, sideBays);
    addBrooklynCableSpan(bridge, nearTower, farTower, mainBays);
    addBrooklynCableSpan(bridge, farTower, farAnchorage, sideBays);

    addBrooklynCableHousings(bridge, nearAnchorage);
    addBrooklynCableHousings(bridge, farAnchorage);
}

void addBrooklynStays(Bridge& bridge)
{
    for (auto tower: {bridge.ends.nearTower, bridge.ends.farTower})
        for (auto direction: {-1.f, 1.f})
            for (auto& cable: brooklynCables)
                addBrooklynStayFan(bridge, cable, tower, direction);
}
} // namespace blendiny::Bridges
