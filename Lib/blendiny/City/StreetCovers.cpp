#include "StreetCovers.h"

#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/Shapes/SohoCovers.h>
#include <blendiny/World/Surface.h>

namespace blendiny::City
{
namespace
{
Render::CoverPlate plateOf(Shapes::CoverKind kind)
{
    switch (kind)
    {
        case Shapes::CoverKind::Sewer:
            return Render::CoverPlate::Sewer;
        case Shapes::CoverKind::Electric:
            return Render::CoverPlate::Electric;
        default:
            return Render::CoverPlate::Water;
    }
}

World::Surface surfaceAround(Shapes::CoverKind kind)
{
    return kind == Shapes::CoverKind::Valve ? World::Surface::Flags
                                            : World::Surface::Asphalt;
}
} // namespace

eacp::Vector<Render::CoverMesh> sohoCoverMeshes(const World::Soho& soho,
                                                const World::Terrain& terrain)
{
    auto meshes = eacp::Vector<Render::CoverMesh> {};

    for (auto& block: soho.blocks)
    {
        auto& mesh = meshes.create();

        for (auto& cover: Shapes::sohoCoversOf(block, soho))
        {
            auto height = terrain.heightAt(cover.middle)
                          + Shapes::groundLevelOf((int) surfaceAround(cover.kind));

            mesh.add({.middle = {cover.middle.x, height, cover.middle.z},
                      .plate = plateOf(cover.kind),
                      .radius = cover.radius,
                      .turn = cover.turn,
                      .cutRadii = cover.cutRadii});
        }
    }

    return meshes;
}
} // namespace blendiny::City
