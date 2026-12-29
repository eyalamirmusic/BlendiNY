#pragma once

#include "Cobbles.h"
#include "GroundPatterns.h"
#include "LightUniforms.h"
#include "Mesh.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
// Writes linear radiance, for a SceneTarget.
struct MeshShader final : EACPModels::Blocks::ComposedProgram
{
    MeshShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;

    // From the vertices to the world, without scaling.
    eacp::GPU::Uniform<eacp::GPU::Float4x4> placement;

    LightUniforms light;
    ShadowUniforms shadow;
    GroundPatterns ground;
    Cobbles cobbles;
};
} // namespace blendiny::Render
