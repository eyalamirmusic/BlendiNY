#pragma once

#include "Landmark.h"

#include <blendiny/World/Tile.h>

namespace blendiny::Landmarks
{
eacp::Span<const Landmark> allLandmarks();

// Null for an ordinary building. Lives as long as the program.
const Landmark* findLandmark(int bin);

// Another than findLandmark() is for tests.
using LandmarkFinder = const Landmark* (*)(int bin);

// Call on every tile that is loaded, before anything reads its buildings.
void correctSizes(eacp::Vector<World::Building>& buildings);

// Puts one building per streetWalls ring in place of the landmarks that have them.
// For buildings that are walked around, not for those that are drawn.
void openStreetLevel(eacp::Vector<World::Building>& buildings,
                     LandmarkFinder landmarkWith = findLandmark);

// The streetWalls of every landmark, in world metres.
eacp::Vector<World::Ring> allStreetWalls();

// Adds the parts of all landmarks' paving that lie in the tile to its ground. Call
// once on every tile that is loaded, before anything reads its ground.
void addPaving(World::Tile& tile);
} // namespace blendiny::Landmarks
