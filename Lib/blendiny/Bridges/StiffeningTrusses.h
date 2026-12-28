#pragma once

#include "Bridge.h"

namespace blendiny::Bridges
{
// One on each side of the road, whose lower chords are inside the lower deck.
struct TrussPlan
{
    // Stations.
    float start = 0.f;
    float end = 0.f;

    float longestBay = 0.f;

    // From the axis to the middle of each truss.
    float offset = 0.f;

    // From the lower road to the middle of the upper chord.
    float rise = 0.f;

    float diagonal = 0.f;

    // Then it also has an upper chord, crossed diagonals, and struts over the road.
    // Otherwise the upper deck hides the chord.
    bool isAboveTheRoad = false;
};

// The bridge has to be cut into pieces already.
void addStiffeningTrusses(Bridge& bridge, const TrussPlan& plan);
} // namespace blendiny::Bridges
