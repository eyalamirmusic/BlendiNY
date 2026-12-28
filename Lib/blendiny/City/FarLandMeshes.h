#pragma once

#include <blendiny/Render/Mesh.h>
#include <blendiny/World/FarLand.h>
#include <blendiny/World/Terrain.h>

namespace blendiny::City
{
// The ground across the rivers with its quay walls, whose feet are under water.
Render::Mesh farGroundOf(const World::FarLand& far);

// One mesh per square of a few kilometres. A building is in the square around its
// position, and can reach outside it. The terrain is Manhattan's.
eacp::Vector<Render::Mesh> farBuildingsOf(const World::FarLand& far,
                                          const World::Terrain& terrain);
} // namespace blendiny::City
