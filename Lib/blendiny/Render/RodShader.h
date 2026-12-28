#pragma once

#include "LightUniforms.h"
#include "Rod.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
using eacp::Maths::Vec2;

inline constexpr auto rodInstanceSlot = 1;
inline constexpr auto rodSides = 4;

// Pixels. A rod is never drawn thinner, so that it has no gaps.
inline constexpr auto narrowestRod = 1.06f;

// One corner of a piece of rod with four sides: all of a square rod, or the half of
// a round one that can be seen. Around the axis x is to the right of the viewer and
// y towards him, in half thicknesses.
struct RodVertex
{
    Vec2 roundPlace;
    Vec2 squarePlace;
    Vec2 squareNormal;

    // 0 at the start of the rod, 1 at its end.
    float end = 0.f;
};

enum class RodPart : std::uint8_t
{
    // As thick as the narrowest rod or thicker.
    Solid,

    // The rest, which is widened to that and as transparent as it is too wide.
    Thin
};

// Draws one part of every rod, and nothing of a rod that has no such part. Writes
// linear radiance, for a SceneTarget.
struct RodShader final : EACPModels::Blocks::ComposedProgram
{
    explicit RodShader(RodPart partToDraw);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    // The size of a pixel in metres, one metre along the view axis.
    eacp::GPU::Uniform<eacp::GPU::Float> pixelSize;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    RodPart part;
};

// Depth only, for a ShadowSource. Rods keep their true thickness.
struct RodCasterShader final : EACPModels::Blocks::ComposedProgram
{
    RodCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;
};
} // namespace blendiny::Render
