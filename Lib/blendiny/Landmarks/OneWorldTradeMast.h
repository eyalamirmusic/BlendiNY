#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
struct MastParts
{
    eacp::Vector<Solid> solids;
    eacp::Vector<ThinBar> thinBars;
};

// The communications ring, the mast and its stays, around the tower's axis.
MastParts oneWorldTradeMast();
} // namespace blendiny::Landmarks
