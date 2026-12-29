#pragma once

#include "CarShader.h"

namespace blendiny::Render
{
// Windows of detailed bodies turn into opaque dark ones between these distances from
// the eye, in metres, so that they look like the plain body's before it takes over.
inline constexpr auto carGlassFadeStart = 45.f;
inline constexpr auto carGlassFadeEnd = carDetailStart;

// The windows of the detailed bodies, blended over what is behind them. Takes the
// vertices from CarDetailShapes::glassVertices.
struct CarGlassShader final : EACPModels::Blocks::ComposedProgram
{
    CarGlassShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    CarShapeUniforms shapes;
    LightUniforms light;
    ShadowUniforms shadow;
};
} // namespace blendiny::Render
