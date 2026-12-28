#pragma once

#include "Landmark.h"

#include <blendiny/Shapes/RoofDetailMesh.h>

namespace blendiny::Landmarks
{
// Adds the landmark's solids to the mesh, in world space.
void addSolids(Shapes::RoofDetailMesh& mesh,
               const Landmark& landmark,
               const World::Terrain& terrain);

// The same for solids of their own, around the frame's centre. Their heights are above
// `base`, itself in metres above sea level.
void addSolids(Shapes::RoofDetailMesh& mesh,
               const eacp::Vector<Solid>& solids,
               const Frame& axis,
               float base = 0.f);
} // namespace blendiny::Landmarks
