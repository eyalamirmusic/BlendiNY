#pragma once

#include <EACPModelsBlocks/Shadows/CascadedShadowReceiver.h>

namespace blendiny::Render
{
class ShadowCaster;

// The sun's shadows as a member of any ComposedProgram: visit it from
// reflectMembers(), set it before drawing and call sunVisibility() from define().
// RenderPass::setUniforms() does not bind the shadow maps, so call
// ShaderProgram::bindTextures() as well. Until set, nothing is in shadow.
class ShadowUniforms
{
public:
    ShadowUniforms();

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // After the caster's draw(), in every frame. The caster must outlive the frame.
    void set(ShadowCaster& caster);
    void setUnshadowed();

    // For LightUniforms::diffuse(). `world` is in metres.
    eacp::GPU::Float sunVisibility(EACPModels::Blocks::ComposedProgram& program,
                                   const eacp::GPU::Float3& world,
                                   const eacp::GPU::Float3& unitNormal,
                                   const eacp::GPU::Float3& towardsSun) const;

private:
    EACPModels::Blocks::CascadedShadowReceiverUniforms cascades;
    eacp::GPU::Texture emptyMap;
};
} // namespace blendiny::Render
