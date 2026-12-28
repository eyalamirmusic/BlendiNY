#pragma once

#include "LightUniforms.h"
#include "RoadPaintMesh.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
// Metres from the eye. Paint fades out between the two.
constexpr auto nearestFadingPaint = 1000.f;
constexpr auto farthestPaint = 1500.f;

// Picks one of a RoadPaintPiece's four corners: 1 for that one, 0 for the others.
struct RoadPaintVertex
{
    eacp::GPU::UNorm8x4 corner;
};

inline constexpr auto roadPaintInstanceSlot = 1;

// Writes linear radiance and opacity, for a SceneTarget that already holds the
// ground. How it keeps paint steady far away is in README.md.
struct RoadPaintShader final : EACPModels::Blocks::ComposedProgram
{
    RoadPaintShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    // Pixels.
    eacp::GPU::Uniform<eacp::GPU::Float2> imageSize;

    // One layer for each RoadPaintSymbol, from roadPaintSymbolImages().
    eacp::GPU::Uniform<eacp::GPU::Texture2DArray> symbols;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> symbolSampler;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    eacp::GPU::Float pixelsPerMetre(const eacp::GPU::Float4& clipPosition,
                                    const eacp::GPU::Float3& direction) const;

    // At the middle of the image.
    eacp::GPU::Float pixelsPerRadian();
};
} // namespace blendiny::Render
