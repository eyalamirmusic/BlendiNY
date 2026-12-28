#pragma once

#include "Bridge.h"

namespace blendiny::Bridges
{
struct DeckPlan
{
    // Of the upper deck, or 0 without one.
    float upperWidth = 0.f;

    // From the axis to the middle of each path.
    float pathOffset = 0.f;
    float pathWidth = 0.f;
    SrgbColour path;
    SrgbColour pathEdge;

    // From the lower road, or from the upper one, to the paths.
    bool pathsAreOnUpperDeck = false;
    float pathRise = 0.f;

    // Above the paths.
    float railHeight = 1.35f;

    // From the axis to the kerbs, which are on the upper deck where there is one.
    float kerbOffset = 0.f;
    bool hasMedian = false;
    bool hasTracks = false;
};

// The height of a path's surface.
float pathHeightAt(const Bridge& bridge, const DeckPlan& plan, float station);

// The roads, paths, rails, kerbs, lamps and edge girders, with the beams under the
// lower deck. The bridge has to be cut into pieces already.
void addDecks(Bridge& bridge, const DeckPlan& plan);
} // namespace blendiny::Bridges
