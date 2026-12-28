#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
inline constexpr auto empireStateLimestone = Shapes::SrgbColour {0xd5, 0xc8, 0xb6};

// What stands on the highest tier, around the tower's axis.
eacp::Vector<Solid> empireStateCrown();
} // namespace blendiny::Landmarks
