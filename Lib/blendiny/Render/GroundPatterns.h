#pragma once

#include "GroundCover.h"
#include "GroundFinish.h"
#include "GroundScans.h"
#include "RoadWear.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// Patina, slab joints, kerb stones, gutters and the grain of asphalt and concrete as
// a member of any ComposedProgram: visit it twice from reflectMembers() and call the
// rest from define(). Bind it with ShaderProgram::bindTextures(). Its address must not
// change.
class GroundPatterns
{
public:
    GroundPatterns();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures that need no sampler. Call it last, as Direct3D only has samplers
    // for the first eight.
    void visitWithoutSamplers(eacp::GPU::ShaderVisitor& visitor);

    // For the vertex stage. `code` is the alpha of MeshVertex::colour, and is 1
    // where the vertex belongs to a strip that lies on another surface.
    static eacp::GPU::Float liesOnGround(const eacp::GPU::Float& code);

    // For the vertex stage: MeshVertex::normal unpacked, also for SoHo's slabs and kerb
    // faces, which carry more there.
    static eacp::GPU::Float3 normalFrom(const eacp::GPU::Float2& packedNormal,
                                        const eacp::GPU::Float& code);

    // For the vertex stage, from the same two: placeOnSlab().
    static eacp::GPU::Float2 onSlabFrom(const eacp::GPU::Float2& packedNormal,
                                        const eacp::GPU::Float& code);

    // For the vertex stage, from the same alpha: the roughness for
    // LightUniforms::sunHighlight(), and 1, or 0 for ponds, which show none.
    static eacp::GPU::Float2 roughnessAndHighlight(const eacp::GPU::Float& code);

    // Adds the scans of asphalt, concrete and grass. The textures must outlive every later
    // draw. Ignored when not valid.
    void show(const GroundTextures& textures)
    {
        scans.show(textures);
        roadWear.show(textures);
    }

    // Adds what traffic and age did to the asphalt, likewise. Its iron covers need the
    // GroundTextures too.
    void show(const RoadWearTextures& textures) { roadWear.show(textures); }

    // For the fragment stage, everything in world metres. Keeps the average colour,
    // but for asphalt, which is as dark as its age makes it.
    // `fromEye` is the place relative to the eye, from its own varying: that of the
    // place is too coarse for derivatives. `onSlab` is onSlabFrom().
    GroundFinish laidOver(EACPModels::Blocks::ComposedProgram& program,
                          const GroundFinish& ground,
                          const eacp::GPU::Float& code,
                          const eacp::GPU::Float3& place,
                          const eacp::GPU::Float3& fromEye,
                          const eacp::GPU::Float2& onSlab) const;

    const GroundScans& groundScans() const { return scans; }

private:
    GroundScans scans;
    RoadWear roadWear;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> noise;
    eacp::GPU::Texture noiseTexture;
};
} // namespace blendiny::Render
