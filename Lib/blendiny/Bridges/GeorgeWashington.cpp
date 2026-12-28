#include "BridgeEntries.h"
#include "Decks.h"
#include "GeorgeWashingtonTowers.h"
#include "Supports.h"
#include "Suspension.h"

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
BentPlan georgeWashingtonBents()
{
    return {.approach = {{-402.48f, -24.f, 24.f},
                         {-379.96f, -24.f, 24.f},
                         {-344.45f, -24.f, 24.f}},
            .approachCapWidth = 50.f,
            .braceReach = 17.f,
            .hasInnerBraces = true,
            .farSpacing = 41.f};
}

// `riverTrim` is taken off its length on the side of the higher stations.
void addGeorgeWashingtonAnchorage(Bridge& bridge,
                                  float station,
                                  const World::Terrain& terrain,
                                  float riverTrim = 0.f)
{
    auto level = bridge.road.heightAt(station) + 0.64f;
    addPier(bridge,
            station - riverTrim * 0.5f,
            {52.f - riverTrim, 43.6f, level - 2.04f},
            terrain);

    for (auto side: {-1.f, 1.f})
        addStone(bridge, station, side * 20.24f, level + 4.f, {4.21f, 13.f, 49.7f});
}
} // namespace

Bridge georgeWashington(const World::Terrain& terrain)
{
    constexpr auto anchorageRoad = 61.4f;
    constexpr auto towerRoad = 62.9f;
    constexpr auto clearOfTheRiverRoad = 0.8f;

    auto ends = Bridge::Ends {-308.928f, -123.f, 943.8f, 1141.92f};
    auto bridge = Bridge {
        .name = "George Washington Bridge",
        .frame = {{-4268.31f, -14283.134f}, 1.883946f},
        .middle = 419.5f,
        .road = {.points = {{-451.f, 51.8f},
                            {ends.nearAnchorage, anchorageRoad},
                            {ends.nearTower, towerRoad},
                            {ends.farTower, towerRoad},
                            {ends.farAnchorage, anchorageRoad},
                            {1290.f, 54.f}},
                 .mainSpan = 2,
                 .crest = 67.2f},
        .ends = ends,
        .upperDeckRise = 8.3f,
        .halfWidth = 18.15f,
        .steel = {{0x8e, 0x93, 0x93}, {0xb6, 0xb9, 0xb6}, {0x5e, 0x68, 0x6a}}};

    bridge.cutIntoPieces();
    addDecks(bridge,
             {.upperWidth = 30.65f,
              .pathOffset = 16.77f,
              .pathWidth = 2.65f,
              .path = {0x94, 0x90, 0x85},
              .pathEdge = bridge.steel.plain,
              .pathsAreOnUpperDeck = true,
              .kerbOffset = 15.23f,
              .hasMedian = true});
    addGeorgeWashingtonSuspension(bridge);
    addBents(bridge, georgeWashingtonBents(), terrain);
    addGeorgeWashingtonAnchorage(
        bridge, ends.nearAnchorage, terrain, clearOfTheRiverRoad);
    addGeorgeWashingtonAnchorage(bridge, ends.farAnchorage, terrain);
    addAbutments(bridge, terrain);
    addGeorgeWashingtonTowers(bridge);

    return bridge;
}
} // namespace blendiny::Bridges
