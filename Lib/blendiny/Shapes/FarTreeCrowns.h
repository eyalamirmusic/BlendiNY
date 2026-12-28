#pragma once

#include "TreeShapes.h"

namespace blendiny::Shapes
{
struct FarCrownPoint
{
    // In template space.
    Vec3 position;
    float shade = 1.f;
};

inline constexpr auto numFarCrownPoints = 12;

// The corners of a stretched icosahedron: the top one, five around the upper
// half, five around the lower half, and the bottom one. Fitted to look like
// treeTemplateOf() in area, outline and colour, so fit them again if it changes.
const std::array<FarCrownPoint, numFarCrownPoints>&
    farCrownPointsOf(World::CrownForm form);
} // namespace blendiny::Shapes
