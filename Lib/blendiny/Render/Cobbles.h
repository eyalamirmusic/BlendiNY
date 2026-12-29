#pragma once

#include "GroundFinish.h"
#include "GroundScans.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// Cobbled roads run along z. Their centre lines lie at the multiples of this many
// metres of x.
constexpr auto cobbledRoadSpacing = 75.f;
constexpr auto cobbledRoadHalfWidth = 4.35f;

// The granite of GroundCover::Cobbles as a member of any ComposedProgram: visit it
// from reflectMembers() and call laidOver() from define(). Bind it with
// ShaderProgram::bindTextures(). Its address must not change.
class Cobbles
{
public:
    Cobbles();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures must outlive every later draw. Until then, and with textures that
    // are not valid, the ground stays as it is.
    void show(const GroundTextures& textures);

    // For the fragment stage, outside any branch. Returns `ground` on other covers.
    // `code` is the alpha of MeshVertex::colour, and `fromEye` the place relative to
    // the eye from its own varying, both in world metres. `scans` are of the same
    // textures and visited by the same program.
    GroundFinish laidOver(EACPModels::Blocks::ComposedProgram& program,
                          const GroundFinish& ground,
                          const eacp::GPU::Float& code,
                          const eacp::GPU::Float3& place,
                          const eacp::GPU::Float3& fromEye,
                          const GroundScans& scans) const;

private:
    eacp::GPU::Uniform<eacp::GPU::Float> isShown;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> noise;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> linearColours;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> normals;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> profile;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> scanSampler;
    eacp::GPU::Texture noiseTexture;
};
} // namespace blendiny::Render
