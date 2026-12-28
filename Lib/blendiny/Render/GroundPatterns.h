#pragma once

#include "GroundCover.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// Patina, slab joints, kerb stones and gutters as a member of any ComposedProgram:
// visit it from reflectMembers() and call the rest from define(). Bind it with
// ShaderProgram::bindTextures(). Its address must not change.
class GroundPatterns
{
public:
    GroundPatterns();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // For the vertex stage. `code` is the alpha of MeshVertex::colour, and is 1
    // where the vertex belongs to a strip that lies on another surface.
    static eacp::GPU::Float liesOnGround(const eacp::GPU::Float& code);

    // For the vertex stage, from the same alpha: the roughness for
    // LightUniforms::sunHighlight(), and 1, or 0 for ponds, which show none.
    static eacp::GPU::Float2 roughnessAndHighlight(const eacp::GPU::Float& code);

    // For the fragment stage, everything in world metres. Keeps the average colour.
    // `fromEye` is the place relative to the eye, from its own varying: that of the
    // place is too coarse for derivatives.
    eacp::GPU::Float3 laidOver(EACPModels::Blocks::ComposedProgram& program,
                               const eacp::GPU::Float3& albedo,
                               const eacp::GPU::Float& code,
                               const eacp::GPU::Float3& place,
                               const eacp::GPU::Float3& fromEye,
                               const eacp::GPU::Float3& unitNormal) const;

private:
    eacp::GPU::Uniform<eacp::GPU::Texture2D> noise;
    eacp::GPU::Texture noiseTexture;
};
} // namespace blendiny::Render
