#pragma once

#include "LightUniforms.h"
#include "Mesh.h"
#include "ShadowUniforms.h"

#include <eacp/Core/Maths/Vec.h>

namespace blendiny::Render
{
using eacp::Maths::Vec2;

// A straight ridge along the edge of a flat roof.
struct ParapetInstance
{
    // The foot of its outer face as world x and z in metres, with the roof on the
    // right.
    Vec2 from;
    Vec2 to;

    // Metres above sea level.
    float roofHeight = 0.f;

    // sRGB, then the height above the roof in metres, at most 1.
    eacp::GPU::UNorm8x4 colourAndHeight;
};

static_assert(sizeof(ParapetInstance) == 24);

// Metres.
inline constexpr auto parapetThickness = 0.227f - 0.065f;

// Metres from the eye to the parapet's middle. Between them, where the usual
// parapet is a pixel high or less in a 1080 pixel view, it shrinks to nothing.
inline constexpr auto parapetShrinkStart = 450.f;
inline constexpr auto farthestParapet = 600.f;

struct ParapetVertex
{
    // From 0 to 1 along the parapet, up it and into the roof.
    Vec3 corner;

    // On the same axes. Octahedral: packedNormal().
    eacp::GPU::SNorm16x2 normal;
};

inline constexpr auto parapetInstanceSlot = 1;

// Writes linear radiance, for a SceneTarget.
struct ParapetShader final : EACPModels::Blocks::ComposedProgram
{
    ParapetShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
    LightUniforms light;
    ShadowUniforms shadow;
};

// Depth only, for a ShadowSource.
struct ParapetCasterShader final : EACPModels::Blocks::ComposedProgram
{
    ParapetCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;

    // The viewer's, not the sun's.
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
};
} // namespace blendiny::Render
