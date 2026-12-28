#pragma once

#include "SceneSurface.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// What stands close enough to a pixel's surface to keep light from it. All are 0
// on a lone plane.
struct NearbySurfaces
{
    // Of everything within half a metre, or more far from the eye.
    eacp::GPU::Float occlusion;

    // Of what is within 18 cm.
    eacp::GPU::Float cavity;

    // What these surfaces send back, weighed by how much they cover.
    eacp::GPU::Float3 light;
};

// For a define(), once per scene. `pixel` is as from fragmentCoordinate(). Looks in
// one of 16 directions, each of which every 4 x 4 pixels hold once.
NearbySurfaces surfacesNear(const eacp::GPU::Uniform<eacp::GPU::Texture2D>& scene,
                            const SceneSurface& surface,
                            const eacp::GPU::Float2& pixel,
                            const eacp::GPU::Float3& position);

// Works out the contact shading of a SceneTarget for a ContactShade. Has the needs
// of its members.
struct ContactShader final : EACPModels::Blocks::ComposedProgram
{
    ContactShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> scene;
    SceneSurface surface;
};
} // namespace blendiny::Render
