#pragma once

#include "Landmark.h"

// Buildings that keep their walls and carry signs. Their frames are turned to the
// street grid, around the middle of the outline.
namespace blendiny::Landmarks::TimesSquareSigns
{
Landmark astorPlaza();
Landmark bowTieBuilding();
Landmark fourTimesSquare();
Landmark marriottMarquis();
Landmark paramountBuilding();
Landmark sevenTimesSquare();
Landmark threeTimesSquare();

Landmark
    keptBuilding(const std::string& name, int bin, World::PointXZ middleOfOutline);
} // namespace blendiny::Landmarks::TimesSquareSigns
