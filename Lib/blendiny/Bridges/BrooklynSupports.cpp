#include "Brooklyn.h"
#include "Supports.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto brooklynStone = SrgbColour {0xa2, 0x9d, 0x93};
constexpr auto brooklynFoot = -4.f;

// From the road to a level inside its deck.
constexpr auto brooklynIntoDeck = 1.4f;

// Stone between two heights, with its size across and along the bridge.
struct BrooklynPost
{
    float station = 0.f;
    float offset = 0.f;
    float bottom = 0.f;
    float top = 0.f;
    float width = 0.f;
    float length = 0.f;
    SrgbColour colour = brooklynStone;
};

void addBrooklynPost(Bridge& bridge, const BrooklynPost& post)
{
    addStone(bridge,
             post.station,
             post.offset,
             (post.bottom + post.top) * 0.5f,
             {post.width, post.top - post.bottom, post.length},
             post.colour);
}

// The two columns under a cap, both of them under the deck.
void addBrooklynColumns(Bridge& bridge, float station, const World::Terrain& terrain)
{
    constexpr auto columnOffset = 8.7f;
    constexpr auto columnWidth = 2.21f;
    constexpr auto columnLength = 2.81f;
    constexpr auto headBelowDeck = 0.134f;
    constexpr auto fromDeckEdge = 1.3f;
    constexpr auto capInset = 0.12f;
    constexpr auto columnColour = SrgbColour {0x80, 0x73, 0x65};
    constexpr auto plinthColour = SrgbColour {0x8d, 0x85, 0x7b};
    constexpr auto capitalColour = SrgbColour {0xa6, 0x95, 0x83};
    constexpr auto capColour = SrgbColour {0x78, 0x65, 0x5a};

    auto [left, right] = brooklynRoadEdgesAt(station);
    auto head =
        bridge.road.heightAt(station) - brooklynRoadDepthAt(station) - headBelowDeck;

    for (auto offset: {std::max(-columnOffset, left + fromDeckEdge),
                       std::min(columnOffset, right - fromDeckEdge)})
    {
        auto ground = terrain.heightAt(bridge.worldAt(offset, station));

        addBrooklynPost(bridge,
                        {station,
                         offset,
                         brooklynFoot,
                         head,
                         columnWidth,
                         columnLength,
                         columnColour});
        addBrooklynPost(bridge,
                        {station,
                         offset,
                         ground - 0.18f,
                         ground + 0.62f,
                         2.67f,
                         3.38f,
                         plinthColour});
        addBrooklynPost(bridge,
                        {station,
                         offset,
                         head - 1.2f,
                         head - 0.09f,
                         2.89f,
                         3.09f,
                         capitalColour});

        bridge.footprints.add({station, offset, columnLength, columnWidth, head});
    }

    addBrooklynPost(bridge,
                    {station,
                     (left + right) * 0.5f,
                     head - 0.63f,
                     head + 0.17f,
                     right - left - 2.f * capInset,
                     2.29f,
                     capColour});
}

// Half circles on piers. There is a pier at both ends.
struct BrooklynVaultRow
{
    float from = 0.f;
    float to = 0.f;
    int numBays = 0;
};

constexpr auto brooklynVaultHalfWidth = 12.24f;

void addBrooklynVaultPier(Bridge& bridge,
                          float station,
                          float length,
                          const World::Terrain& terrain)
{
    constexpr auto pilasterOffset = 12.34f;
    constexpr auto pilasterWidth = 0.67f;
    constexpr auto plinthOffset = 12.42f;
    constexpr auto plinthWidth = 0.88f;
    constexpr auto plinthColour = SrgbColour {0x88, 0x74, 0x60};

    auto top = bridge.road.heightAt(station) - brooklynIntoDeck;
    auto plinthLength = length + 0.15f;

    for (auto side: {-1.f, 1.f})
    {
        auto ground = terrain.heightAt(bridge.worldAt(side * plinthOffset, station));

        addBrooklynPost(bridge,
                        {station,
                         side * pilasterOffset,
                         brooklynFoot,
                         top,
                         pilasterWidth,
                         length - 0.32f});
        addBrooklynPost(bridge,
                        {station,
                         side * plinthOffset,
                         ground - 0.11f,
                         ground + 0.73f,
                         plinthWidth,
                         plinthLength,
                         plinthColour});
    }

    auto width = 2.f * plinthOffset + plinthWidth;
    bridge.footprints.add({station, 0.f, plinthLength, width, top});
}

struct BrooklynVaultBay
{
    float middle = 0.f;
    float radius = 0.f;

    // Of its walls, on both sides of the opening.
    float from = 0.f;
    float to = 0.f;
};

void addBrooklynVault(Bridge& bridge, const BrooklynVaultBay& bay)
{
    constexpr auto crownBelowRoad = 3.01f;
    constexpr auto overlap = 0.01f;
    constexpr auto numSteps = 16;

    auto [middle, radius, from, to] = bay;
    auto lowestRoad = std::min(bridge.road.heightAt(from), bridge.road.heightAt(to));
    auto springing = lowestRoad - crownBelowRoad - radius;
    auto levelTop = lowestRoad - brooklynIntoDeck - overlap;

    auto wall = Landmarks::Archway {.left = from - bridge.middle,
                                    .right = to - bridge.middle,
                                    .foot = brooklynFoot,
                                    .top = levelTop,
                                    .back = -brooklynVaultHalfWidth,
                                    .front = brooklynVaultHalfWidth};

    for (auto step = 0; step <= numSteps; ++step)
    {
        auto turn = eacp::Maths::radians(180.f * (float) step / (float) numSteps);
        wall.curve.add({middle - bridge.middle - radius * std::cos(turn),
                        springing + radius * std::sin(turn)});
    }

    bridge.add(middle,
               {.shape = std::move(wall),
                .colour = brooklynStone,
                .firstTurn = eacp::Maths::radians(90.f)});

    addBrooklynBlock(
        bridge,
        {from, to, {-brooklynVaultHalfWidth, brooklynVaultHalfWidth}, brooklynStone},
        [&](float station)
        { return bridge.road.heightAt(station) - brooklynIntoDeck + overlap; },
        [&](float) { return levelTop - overlap; });
}

void addBrooklynVaultRow(Bridge& bridge,
                         const BrooklynVaultRow& row,
                         const World::Terrain& terrain)
{
    constexpr auto radiusShare = 0.408f;

    auto spacing = (row.to - row.from) / (float) row.numBays;
    auto radius = spacing * radiusShare;
    auto pierLength = spacing - 2.f * radius;

    for (auto pier = 0; pier <= row.numBays; ++pier)
    {
        auto station = row.from + spacing * (float) pier;
        addBrooklynVaultPier(bridge, station, pierLength, terrain);

        if (pier == row.numBays)
            break;

        auto isLast = pier + 1 == row.numBays;
        auto end = station + spacing;

        addBrooklynVault(bridge,
                         {station + spacing * 0.5f,
                          radius,
                          pier == 0 ? station - pierLength * 0.5f : station,
                          isLast ? end + pierLength * 0.5f : end});
    }
}

void addBrooklynAnchorage(Bridge& bridge, float station)
{
    constexpr auto width = 31.74f;
    constexpr auto length = 39.f;
    constexpr auto buttressOffset = 15.91f;
    constexpr auto buttressWidth = 1.f;
    constexpr auto lipColour = SrgbColour {0xb7, 0xa5, 0x8f};
    constexpr auto capitalColour = SrgbColour {0xa6, 0x93, 0x7d};

    auto top = bridge.road.heightAt(station) - 1.71f;

    addBrooklynPost(bridge, {station, 0.f, brooklynFoot, top, width, length});
    addBrooklynPost(bridge,
                    {station, 0.f, top - 1.635f, top - 0.085f, 32.22f, 39.61f});
    addBrooklynPost(
        bridge,
        {station, 0.f, top - 0.095f, top + 0.215f, 32.68f, 39.94f, lipColour});
    addBrooklynPost(bridge, {station, 0.f, -0.19f, 2.65f, 32.49f, 39.78f});

    for (auto side: {-1.f, 1.f})
        for (auto along: {-17.f, -10.f, -3.f, 3.f, 10.f, 17.f})
        {
            addBrooklynPost(bridge,
                            {station + along,
                             side * buttressOffset,
                             brooklynFoot,
                             top - 1.f,
                             buttressWidth,
                             1.66f});
            addBrooklynPost(bridge,
                            {station + along,
                             side * 15.98f,
                             top - 1.65f,
                             top - 1.01f,
                             1.21f,
                             2.26f,
                             capitalColour});
        }

    addBrooklynBlock(
        bridge,
        {station - length * 0.5f,
         station + length * 0.5f,
         {-brooklynVaultHalfWidth, brooklynVaultHalfWidth},
         brooklynStone},
        [&](float place) { return bridge.road.heightAt(place) - brooklynIntoDeck; },
        [&](float) { return top - 1.2f; });

    bridge.footprints.add(
        {station, 0.f, length, 2.f * buttressOffset + buttressWidth, top});
}
} // namespace

void addBrooklynSupports(Bridge& bridge, const World::Terrain& terrain)
{
    constexpr auto columnStations = std::to_array<float>({124.f,
                                                          152.f,
                                                          170.f,
                                                          201.f,
                                                          404.f,
                                                          451.f,
                                                          1657.f,
                                                          1690.f,
                                                          1728.f,
                                                          1762.f,
                                                          1796.f,
                                                          1816.f});
    constexpr auto toAnchorageMiddle = 16.f;
    constexpr auto toVaults = 36.f;

    auto [nearAnchorage, nearTower, farTower, farAnchorage] = bridge.ends;

    for (auto station: columnStations)
        addBrooklynColumns(bridge, station, terrain);

    addBrooklynVaultRow(bridge, {207.f, 394.f, 14}, terrain);
    addBrooklynVaultRow(bridge, {456.f, nearAnchorage - toVaults, 2}, terrain);
    addBrooklynVaultRow(bridge, {farAnchorage + toVaults, 1646.f, 3}, terrain);

    addBrooklynAnchorage(bridge, nearAnchorage - toAnchorageMiddle);
    addBrooklynAnchorage(bridge, farAnchorage + toAnchorageMiddle);
}
} // namespace blendiny::Bridges
