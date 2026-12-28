#pragma once

#include <blendiny/Render/Mesh.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/World/Points.h>

namespace blendiny::City
{
// From 0 for clear water to 1 for brown, as in WaterRenderer::addPond().
float tanninOfWaterAt(World::PointXZ point);

struct GroundWithPonds
{
    // Has no `kerbs`.
    Shapes::GroundMesh dryGround;

    // For WaterRenderer::addPond().
    Render::Mesh ponds;
};

GroundWithPonds separatePonds(Shapes::GroundMesh ground);
} // namespace blendiny::City
