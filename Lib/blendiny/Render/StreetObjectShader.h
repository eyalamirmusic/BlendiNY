#pragma once

#include "LightUniforms.h"
#include "ShadowUniforms.h"
#include "StreetObjectShapes.h"

namespace blendiny::Render
{
// One object as the GPU reads it.
struct StreetObjectInstance
{
    // World metres, on the pavement.
    Vec3 foot;

    // The yaw, StreetObjectPart::fadeEnd(), then how far the ground rises per metre
    // along the object's own x and z axes.
    eacp::GPU::Float16x4 yawFadeEndAndSlope;

    // sRGB; alpha is unused.
    eacp::GPU::UNorm8x4 tint;
};

static_assert(sizeof(StreetObjectInstance) == 24);

inline constexpr auto streetObjectInstanceSlot = 1;

// One vertex of one object, in the vertex stage.
struct PlacedStreetObjectVertex
{
    PlacedStreetObjectVertex(EACPModels::Blocks::ComposedProgram& program,
                             const eacp::GPU::Float3& eye);

    eacp::GPU::Float3 turned(const eacp::GPU::Float3& vector) const;

    // World metres.
    eacp::GPU::Float3 position;

    // 1 while the object is whole, 0 where it is too far away to be drawn.
    eacp::GPU::Float shownShare;

    eacp::GPU::Float footHeight;
    eacp::GPU::Float cosine;
    eacp::GPU::Float sine;
};

// Writes linear radiance, for a SceneTarget.
struct StreetObjectShader final : EACPModels::Blocks::ComposedProgram
{
    StreetObjectShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    LightUniforms light;
    ShadowUniforms shadow;
};

// Depth only, for a ShadowSource. As an object dissolves, its shadow shortens.
struct StreetObjectCasterShader final : EACPModels::Blocks::ComposedProgram
{
    StreetObjectCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;

    // The viewer's, not the sun's.
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
};
} // namespace blendiny::Render
