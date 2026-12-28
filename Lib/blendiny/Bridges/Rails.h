#pragma once

#include "Decks.h"

namespace blendiny::Bridges
{
// Along both edges of both paths. The bridge has to be cut into pieces already.
void addRails(Bridge& bridge, const DeckPlan& plan);
} // namespace blendiny::Bridges
