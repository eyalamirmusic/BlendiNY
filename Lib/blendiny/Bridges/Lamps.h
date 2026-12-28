#pragma once

#include "Decks.h"

namespace blendiny::Bridges
{
// On the kerbs over the road, and on one edge of each path. The bridge has to be cut
// into pieces already.
void addLamps(Bridge& bridge, const DeckPlan& plan);
} // namespace blendiny::Bridges
