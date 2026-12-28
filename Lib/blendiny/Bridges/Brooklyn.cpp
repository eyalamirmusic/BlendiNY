#include "Brooklyn.h"
#include "BridgeEntries.h"
#include "BrooklynRamps.h"

namespace blendiny::Bridges
{
// Ported from districts/brooklyn.js and brooklynApproach.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
Bridge brooklyn(const World::Terrain& terrain)
{
    constexpr auto anchorageRoad = 27.55f;
    constexpr auto towerRoad = 37.68f;

    auto ends = brooklynEnds;
    auto bridge = Bridge {
        .name = "Brooklyn Bridge",
        .frame = {{1250.199f, 1329.607f}, -1.80986f},
        .middle = 917.f,
        .road = {.points = {{42.f, 12.553f},
                            {58.874f, 13.0362f},
                            {66.f, 13.677f},
                            {78.f, 14.816f},
                            {85.f, 15.418f},
                            {90.f, 15.694f},
                            {96.f, 15.839f},
                            {106.f, 15.912f},
                            {124.f, 15.967f},
                            {146.f, 16.018f},
                            {161.f, 16.114f},
                            {brooklynMainRoadStart, 16.5026f},
                            {352.f, 22.9665f},
                            {ends.nearAnchorage, anchorageRoad},
                            {ends.nearTower, towerRoad},
                            {ends.farTower, towerRoad},
                            {ends.farAnchorage, anchorageRoad},
                            {1640.f, 25.1f},
                            {1755.f, 19.56f},
                            {1814.f, 15.9746f},
                            {1833.f, 15.381f}},
                 .mainSpan = 14,
                 .crest = 42.2f},
        .ends = ends,
        .halfWidth = 13.05f,
        .longestDeckStep = 20.f,
        .steel = {{0xa8, 0x80, 0x69}, {0xb9, 0x98, 0x82}, {0x59, 0x44, 0x3a}}};

    bridge.cutIntoPieces();
    addBrooklynRoadway(bridge);
    addBrooklynPromenade(bridge);
    addBrooklynTrusses(bridge);
    addBrooklynCables(bridge);
    addBrooklynStays(bridge);
    addBrooklynRails(bridge);
    addBrooklynLamps(bridge);
    addBrooklynSupports(bridge, terrain);
    addBrooklynTowers(bridge);
    addBrooklynRamps(bridge, terrain);
    addBrooklynPlaza(bridge);

    return bridge;
}
} // namespace blendiny::Bridges
