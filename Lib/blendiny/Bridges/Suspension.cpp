#include "Suspension.h"

#include "Cables.h"
#include "StiffeningTrusses.h"

namespace blendiny::Bridges
{
// Sizes and colours are from districts/bridges.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
void addWilliamsburgSuspension(Bridge& bridge)
{
    addStiffeningTrusses(bridge,
                         {.start = bridge.ends.nearAnchorage - 135.f,
                          .end = bridge.ends.farAnchorage + 85.f,
                          .longestBay = 7.62f,
                          .offset = 10.26f,
                          .rise = 11.61f,
                          .diagonal = 0.42f,
                          .isAboveTheRoad = true});

    addCables(bridge,
              {.innerOffset = 9.53f,
               .outerOffset = 11.38f,
               .diameter = 0.526f,
               .colour = {0x9e, 0x9a, 0x90},
               .heightAtTowers = 90.638f,
               .heightAtMidspan = 57.34f,
               .heightAtAnchorages = 42.7f,
               .sideSag = 0.91f,
               .mainBays = 65,
               .sideBays = 12,
               .hangerRise = 11.5f,
               .bracketStart = 9.28f});
}

void addGeorgeWashingtonSuspension(Bridge& bridge)
{
    constexpr auto trussInset = 60.f;

    addStiffeningTrusses(bridge,
                         {.start = bridge.road.start() + trussInset,
                          .end = bridge.road.end() - trussInset,
                          .longestBay = 10.8f,
                          .offset = 14.97f,
                          .rise = 7.97f,
                          .diagonal = 0.34f});

    addCables(bridge,
              {.innerOffset = 15.1f,
               .outerOffset = 18.34f,
               .diameter = 0.972f,
               .colour = {0xb8, 0xb5, 0xa8},
               .heightAtTowers = 180.559f,
               .heightAtMidspan = 79.82f,
               .heightAtAnchorages = 68.66f,
               .sideSag = 10.3f,
               .mainBays = 116,
               .sideBays = 26,
               .sideSpansHang = true,
               .hangerRise = -0.5f,
               .bracketStart = 15.f});
}
} // namespace blendiny::Bridges
