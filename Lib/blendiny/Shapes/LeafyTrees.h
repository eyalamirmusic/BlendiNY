#pragma once

#include "TreeShapes.h"

namespace blendiny::Shapes
{
// A trunk, limbs and twigs that carry leaf cards, for trees up close. The cards
// fill the crown of treeTemplateOf(), show leafMaskOf() and are seen from both
// sides. Their normals lean away from the middle of the crown.
TreeMesh leafyTreeTemplateOf(World::CrownForm form);
} // namespace blendiny::Shapes
