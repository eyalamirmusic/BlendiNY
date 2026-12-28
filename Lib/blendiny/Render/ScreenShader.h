#pragma once

#include "LightUniforms.h"
#include "ScreenMesh.h"

namespace blendiny::Render
{
// Signs that shine by themselves, so sun and shade leave them alone. Only the air
// in front of them counts. Writes linear radiance, for a SceneTarget.
struct ScreenShader final : eacp::GPU::ShaderProgram
{
    ScreenShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float> seconds;
    LightUniforms light;
};
} // namespace blendiny::Render
