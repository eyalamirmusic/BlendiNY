#pragma once

#include "MeshRenderer.h"
#include "WallShader.h"

#include <span>

namespace blendiny::Render
{
// Main thread only.
class WallRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit WallRenderer(int sampleCount,
                          WallColours colours = WallColours::building);

    // `mesh` is not needed afterwards. An empty one is ignored.
    void add(const WallMesh& mesh);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster) { shader.shadow.set(caster); }

    // Of the next draw(). They must outlive every later one. Until set, all bricks and
    // joints are generated.
    void setWallScans(const WallScanTextures& textures)
    {
        shader.material.scans.show(textures);
    }

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    // The vertices are WallVertex. Holds until the next add().
    std::span<const EACPModels::Blocks::GpuMesh> uploadedMeshes() const
    {
        return meshes;
    }

    int meshCount() const { return meshes.size(); }

    // Vertices, indices and records.
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    struct Records
    {
        eacp::GPU::Buffer walls;
        eacp::GPU::Buffer buildings;
    };

    WallShader shader;
    eacp::Vector<EACPModels::Blocks::GpuMesh> meshes;

    // One per mesh.
    eacp::Vector<Records> records;

    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
