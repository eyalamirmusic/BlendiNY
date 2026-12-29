#pragma once

#include <blendiny/Render/CoverMesh.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Terrain.h>

namespace blendiny::City
{
// The iron covers in SoHo's roads and sidewalks, for CoverRenderer::add(): one mesh for
// each of its blocks, in the same order.
eacp::Vector<Render::CoverMesh> sohoCoverMeshes(const World::Soho& soho,
                                                const World::Terrain& terrain);
} // namespace blendiny::City
