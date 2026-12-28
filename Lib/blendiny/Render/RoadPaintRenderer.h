#pragma once

#include "MeshRenderer.h"
#include "RoadPaintShader.h"

namespace blendiny::Render
{
// Main thread only.
class RoadPaintRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit RoadPaintRenderer(int sampleCount);

    // `mesh` is not needed afterwards. An empty one is ignored.
    void add(const RoadPaintMesh& mesh);

    // Call after the ground has been drawn in the same pass, which must come from
    // SceneTarget::beginPass(). The projection must be from
    // Mat4::perspectiveReversedZ, and `imageSize` is in pixels.
    void draw(eacp::GPU::RenderPass& pass,
              const Mat4& viewProjection,
              const Vec3& eye,
              const eacp::Maths::Vec2& imageSize);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster) { shader.shadow.set(caster); }

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    int meshCount() const { return meshes.size(); }
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    struct UploadedMesh
    {
        Bounds bounds;
        eacp::GPU::Buffer pieces;
        int numPieces = 0;
    };

    RoadPaintShader shader;
    eacp::GPU::Texture symbols;
    EACPModels::Blocks::GpuMesh quad;
    eacp::Vector<UploadedMesh> meshes;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
