#pragma once

#include "CoverShader.h"
#include "MeshRenderer.h"

namespace blendiny::Render
{
// Main thread only.
class CoverRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit CoverRenderer(int sampleCount);

    // `mesh` is not needed afterwards. An empty one is ignored.
    void add(const CoverMesh& mesh);

    // Must outlive every later draw(), which draws nothing until this is set.
    void setPlates(const CoverPlateTexture& plates);

    // Call after the ground has been drawn in the same pass and before anything that
    // stands on it: the depth stays that of the ground. The pass must come from
    // SceneTarget::beginPass(), and the projection from Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light) { shader.light.set(light); }

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster) { shader.shadow.set(caster); }

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    int meshCount() const { return meshes.size(); }
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    CoverShader shader;
    eacp::Vector<EACPModels::Blocks::GpuMesh> meshes;
    bool hasPlates = false;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
