#pragma once

#include "ClipBank.h"

// The clips share one random stream, so each depends on the draws of those
// before it. makeCityClips() calls these in Blendi's order, and each fills in its
// clips in that order too.
namespace blendiny::Sound
{
void addFootsteps(CityClips& clips, RandomStream& random);
void addStreetClips(CityClips& clips, RandomStream& random);
void addParkClips(CityClips& clips, RandomStream& random);
void addRowing(CityClips& clips, RandomStream& random);
void addBicycleClips(CityClips& clips, RandomStream& random);
void addCarriageClips(CityClips& clips, RandomStream& random);
} // namespace blendiny::Sound
