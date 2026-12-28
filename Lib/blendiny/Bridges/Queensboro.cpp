#include "BridgeEntries.h"
#include "Decks.h"
#include "QueensboroTowers.h"
#include "QueensboroTrusses.h"
#include "Supports.h"

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The far end is higher than there: it reaches the
// ground.
namespace
{
BentPlan queensboroBents()
{
    return {.approach = {{-722.89f, -16.f, 6.5f},
                         {-694.83f, -10.75f, 6.75f},
                         {-666.78f, -10.75f, 7.f},
                         {-638.72f, -10.75f, 6.75f},
                         {-610.67f, -8.75f, 8.75f},
                         {-582.61f, -15.75f, 17.f},
                         {-554.56f, -14.25f, 17.25f}},
            .approachCapWidth = 37.f,
            .braceReach = 13.5725f,
            .hasInnerBraces = true,
            .farSpacing = 31.f};
}
} // namespace

Bridge queensboro(const World::Terrain& terrain)
{
    constexpr auto anchorageRoad = 38.f;
    constexpr auto towerRoad = 42.f;

    // Two more towers stand between these.
    auto ends = Bridge::Ends {-526.5036f, -383.4f, 468.8208f, 608.724f};
    auto bridge = Bridge {
        .name = "Queensboro Bridge",
        .frame = {{1377.293f, -5339.653f}, -1.517122f},
        .middle = 168.f,
        .road = {.points = {{-779.f, 19.1f},
                            {ends.nearAnchorage, anchorageRoad},
                            {ends.nearTower, towerRoad},
                            {ends.farTower, towerRoad},
                            {ends.farAnchorage, anchorageRoad},
                            {1115.f, 5.4f}},
                 .mainSpan = 2,
                 .crest = 43.9f},
        .ends = ends,
        .upperDeckRise = 6.2f,
        .halfWidth = 15.25f,
        .steel = {{0x94, 0x83, 0x6e}, {0xb7, 0xa9, 0x93}, {0x6d, 0x62, 0x57}}};

    bridge.cutIntoPieces();
    addDecks(bridge,
             {.upperWidth = 18.35f,
              .pathOffset = 13.84f,
              .pathWidth = 2.65f,
              .path = {0x94, 0x90, 0x85},
              .pathEdge = bridge.steel.plain,
              .kerbOffset = 9.12f,
              .hasMedian = true});
    addBents(bridge, queensboroBents(), terrain);

    for (auto station: {ends.nearAnchorage, ends.farAnchorage})
        addPier(bridge,
                station,
                {12.f, 31.f, bridge.road.heightAt(station) - 1.32f},
                terrain);

    addAbutments(bridge, terrain);
    addQueensboroTowers(bridge, terrain);
    addQueensboroTrusses(bridge);
    return bridge;
}
} // namespace blendiny::Bridges
