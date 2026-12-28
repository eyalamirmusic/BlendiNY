#pragma once

#include "MeshRenderer.h"
#include "ScreenShader.h"

namespace blendiny::Render
{
// Signs that look the same in the sun and in the shade. They cast no shadow: what
// they hang on does. Main thread only.
class ScreenRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit ScreenRenderer(int sampleCount);

    // `mesh` is not needed afterwards. An empty one is ignored.
    void add(const ScreenMesh& mesh);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    // Of the next draw(): only its air counts. Until set, that at street level.
    void setLight(const Light& light) { shader.light.set(light); }

    // Of the next draw(). The pictures are a function of this alone. Keep it below
    // a day: precision runs out after that.
    void setTime(float seconds) { shader.seconds = seconds; }

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    int meshCount() const { return meshes.size(); }
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    ScreenShader shader;
    eacp::Vector<EACPModels::Blocks::GpuMesh> meshes;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
