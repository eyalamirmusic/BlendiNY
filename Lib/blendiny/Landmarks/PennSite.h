#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
// The place is from districts/penn.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md. The Garden, Penn 2 and the Farley building
// share it.
constexpr auto pennSite = Frame {{-1103.49f, -2966.90f}, 0.06275f};

// The frame of a building whose centre and turn are measured from the site's.
inline Frame onPennSite(const Frame& local)
{
    return {pennSite.toWorld(local.centre), pennSite.turn + local.turn};
}
} // namespace blendiny::Landmarks
