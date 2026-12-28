#pragma once

#include "Landmark.h"

namespace blendiny::Landmarks
{
// What belongs to Madison Square Garden besides its drum: the headhouse on Eighth
// Avenue with its two glazed entrance towers, and the hall that joins the drum to
// Penn 2. All in the landmark's own metres.
struct GardenWings
{
    eacp::Vector<Tier> tiers {};
    eacp::Vector<SolidGroup> solidGroups {};
    eacp::Vector<World::Ring> streetWalls {};
};

GardenWings gardenWings();
} // namespace blendiny::Landmarks
