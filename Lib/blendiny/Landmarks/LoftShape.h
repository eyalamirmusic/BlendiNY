#pragma once

#include "Landmark.h"

#include <blendiny/Shapes/RoofDetailMesh.h>

namespace blendiny::Landmarks
{
// The frame's centre is on the solids' axis. The base is in metres above sea level.
void addLoft(Shapes::RoofDetailMesh& mesh,
             const Loft& loft,
             const Frame& frame,
             float base,
             Shapes::SrgbColour colour);
} // namespace blendiny::Landmarks
