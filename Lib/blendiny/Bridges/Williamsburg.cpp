#include "BridgeEntries.h"
#include "Decks.h"
#include "Supports.h"
#include "Suspension.h"
#include "WilliamsburgTowers.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The far end is higher than there: it reaches the
// ground.
namespace
{
constexpr auto williamsburgBlockOffset = 14.4f;

// Blind, on a face of the anchorage. `outwards` is 1 on the face towards Manhattan.
void addBlindArch(
    Bridge& bridge, float station, float offset, float springing, float outwards)
{
    constexpr auto radius = 7.1f;
    constexpr auto half = 0.45f;
    constexpr auto numSteps = 16;

    auto arch = Landmarks::Sweep {.section = {{-half, -half, {}},
                                              {-half, half, {}},
                                              {half, half, {}},
                                              {half, -half, {}}}};

    for (auto step = 0; step <= numSteps; ++step)
    {
        auto share = (float) step / (float) numSteps;
        auto turn = eacp::Maths::radians(180.f * share);
        auto upwards = Vec3 {-outwards * std::cos(turn), std::sin(turn), 0.f};
        auto middle = bridge.at(offset, springing, station);

        arch.path.add({middle + upwards * radius, upwards, {0.f, 0.f, outwards}});
    }

    bridge.add(station, {std::move(arch), masonryLip});
}

// `riverTrim` is taken off its length on the side of the higher stations.
void addWilliamsburgAnchorage(Bridge& bridge,
                              float anchorage,
                              const World::Terrain& terrain,
                              float riverTrim = 0.f)
{
    auto length = 31.f - riverTrim;
    auto station = anchorage - riverTrim * 0.5f;
    constexpr auto width = 39.8f;
    constexpr auto lowestCourse = 4.6f;
    constexpr auto courseSpacing = 4.82f;
    constexpr auto courseColour = SrgbColour {0x76, 0x6f, 0x64};

    auto level = bridge.road.heightAt(anchorage) + 0.64f;
    addPier(bridge, station, {length, width, level - 2.91f}, terrain);

    for (auto height = lowestCourse; height < level - 4.f; height += courseSpacing)
        addStone(bridge,
                 station,
                 0.f,
                 height,
                 {40.48f, 0.33f, length + 0.6f},
                 courseColour);

    for (auto side: {-1.f, 1.f})
    {
        auto offset = side * williamsburgBlockOffset;
        addStone(bridge, station, offset, level + 2.93f, {5.54f, 13.1f, length});
        addStone(bridge,
                 station,
                 offset,
                 level + 9.55f,
                 {6.44f, 0.84f, length + 0.7f},
                 masonryLip);

        for (auto outwards: {-1.f, 1.f})
            addBlindArch(bridge,
                         station - outwards * (length * 0.5f + 0.08f),
                         side * 9.33f,
                         level - 15.f,
                         outwards);
    }
}

BentPlan williamsburgBents()
{
    return {.approach = {{-881.66f, -3.f, 2.75f},
                         {-840.99f, -3.f, 2.75f},
                         {-800.32f, -3.f, 3.f},
                         {-759.65f, -3.f, 3.f},
                         {-718.98f, -3.25f, 2.75f},
                         {-678.31f, -3.f, 2.75f},
                         {-637.65f, -3.5f, 2.75f},
                         {-596.98f, -3.f, 2.75f},
                         {-556.31f, -3.25f, 2.75f},
                         {-515.64f, -3.5f, 2.75f},
                         {-474.97f, -3.5f, 2.75f},
                         {-434.3f, -3.25f, 2.75f},
                         {-393.63f, -3.25f, 2.75f},
                         {-342.96f, -2.75f, 2.75f},
                         {-312.29f, -3.25f, 2.75f},
                         {-267.62f, -3.f, 2.75f},
                         {-230.95f, -3.f, 2.75f},
                         {-190.28f, -2.75f, 2.75f}},
            .approachCapWidth = 33.66f,
            .braceReach = 16.02f,
            .farSpacing = 41.f};
}
} // namespace

Bridge williamsburg(const World::Terrain& terrain)
{
    constexpr auto anchorageRoad = 34.1f;
    constexpr auto towerRoad = 40.9f;
    constexpr auto clearOfTheRiverStreet = 3.f;

    auto ends = Bridge::Ends {-149.6132f, 32.2f, 519.88f, 701.6932f};
    auto bridge = Bridge {
        .name = "Williamsburg Bridge",
        .frame = {{2498.007f, -459.202f}, -1.379165f},
        .middle = 151.f,
        .road = {.points = {{-963.f, 8.77f},
                            {ends.nearAnchorage, anchorageRoad},
                            {ends.nearTower, towerRoad},
                            {ends.farTower, towerRoad},
                            {ends.farAnchorage, anchorageRoad},
                            {1265.f, 14.1f}},
                 .mainSpan = 2,
                 .crest = 44.3f},
        .ends = ends,
        .halfWidth = 18.f,
        .steel = {{0x79, 0x6e, 0x62}, {0xa8, 0x96, 0x82}, {0x50, 0x49, 0x42}}};

    bridge.cutIntoPieces();
    addDecks(bridge,
             {.pathOffset = 2.55f,
              .pathWidth = 4.34f,
              .path = {0x96, 0x80, 0x77},
              .pathEdge = {0x94, 0x48, 0x41},
              .pathRise = 6.55f,
              .railHeight = 2.22f,
              .kerbOffset = 17.6f,
              .hasTracks = true});
    addWilliamsburgSuspension(bridge);
    addBents(bridge, williamsburgBents(), terrain);
    addWilliamsburgAnchorage(
        bridge, ends.nearAnchorage, terrain, clearOfTheRiverStreet);
    addWilliamsburgAnchorage(bridge, ends.farAnchorage, terrain);
    addWilliamsburgTowers(bridge, terrain);
    addAbutments(bridge, terrain);

    return bridge;
}
} // namespace blendiny::Bridges
