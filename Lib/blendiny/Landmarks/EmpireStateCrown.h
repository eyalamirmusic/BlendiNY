#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
inline constexpr auto empireStateLimestone = Shapes::SrgbColour {0xd5, 0xc8, 0xb6};

struct CrownParts
{
    eacp::Vector<Solid> solids;
    eacp::Vector<ThinBar> thinBars;
};

// What stands on the highest tier, around the tower's axis.
CrownParts empireStateCrown();
} // namespace blendiny::Landmarks
