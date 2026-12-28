#pragma once

#include <blendiny/Render/RoadPaintMesh.h>
#include <blendiny/Shapes/RoadMarkingMesh.h>

namespace blendiny::City
{
// The fills of cycle and bus lanes come first, so that the lines cover them.
Render::RoadPaintMesh roadPaintOf(const Shapes::RoadMarkingMesh& markings);
} // namespace blendiny::City
