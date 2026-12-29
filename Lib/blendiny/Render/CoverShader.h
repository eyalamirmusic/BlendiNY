#pragma once

#include "CoverMesh.h"
#include "LightUniforms.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
// Iron covers on a level ground. Writes linear radiance, for a SceneTarget.
struct CoverShader final : EACPModels::Blocks::ComposedProgram
{
    CoverShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;

    // Those of a CoverPlateTexture.
    eacp::GPU::Uniform<eacp::GPU::Texture2D> plates;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> plateSampler;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    eacp::GPU::Float3 ironRadiance(const eacp::GPU::Float3& albedo,
                                   const eacp::GPU::Float3& unitNormal,
                                   const eacp::GPU::Float3& worldPosition,
                                   const eacp::GPU::Float& sunVisibility);
};
} // namespace blendiny::Render
