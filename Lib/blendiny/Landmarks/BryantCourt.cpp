#include "LandmarkEntries.h"

namespace blendiny::Landmarks
{
// The size is from districts/fortySecond.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
Landmark bryantCourt()
{
    return {.name = "120 West 42nd Street",
            .bins = {1090617},
            .correctedSize = Landmark::Size {.height = 25.91f, .floors = 4}};
}
} // namespace blendiny::Landmarks
