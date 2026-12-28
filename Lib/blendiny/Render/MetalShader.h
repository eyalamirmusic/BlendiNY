#pragma once

#include "LightUniforms.h"
#include "Mesh.h"
#include "ShadowUniforms.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// Stainless steel high above the streets, tinted by the vertex's colour: it mirrors
// a dark city below, the sky above and the sun. Of MeshVertex, whatever its cover.
// Writes linear radiance, for a SceneTarget.
struct MetalShader final : EACPModels::Blocks::ComposedProgram
{
    MetalShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;

    // From the vertices to the world, without scaling.
    eacp::GPU::Uniform<eacp::GPU::Float4x4> placement;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    eacp::GPU::Float3 radianceOf(const eacp::GPU::Float3& albedo,
                                 const eacp::GPU::Float3& unitNormal,
                                 const eacp::GPU::Float3& worldPosition,
                                 const eacp::GPU::Float& sunVisibility) const;
};
} // namespace blendiny::Render
