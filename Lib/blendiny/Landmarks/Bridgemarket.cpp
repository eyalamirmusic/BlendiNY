#include "LandmarkEntries.h"

namespace blendiny::Landmarks
{
// The height is from districts/sutton.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md. It keeps the roof under the
// Queensboro Bridge's road.
Landmark bridgemarket()
{
    return {.name = "Bridgemarket",
            .bins = {1045270},
            .correctedSize = Landmark::Size {.height = 14.8f, .floors = 5}};
}
} // namespace blendiny::Landmarks
