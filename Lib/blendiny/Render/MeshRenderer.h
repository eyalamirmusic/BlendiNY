#pragma once

#include "MeshShader.h"
#include "MetalShader.h"

#include <EACPModelsBlocks/Mesh/GpuMesh.h>

#include <span>

namespace blendiny::Render
{
using eacp::Maths::Mat4;

struct DrawCounts
{
    int meshes = 0;
    std::int64_t triangles = 0;
};

// Main thread only.
class MeshRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit MeshRenderer(int sampleCount);

    // `mesh` is not needed afterwards. An empty one is ignored.
    void add(const Mesh& mesh);

    // The same for one that casts no shadow, though shadows fall on it: a large
    // flat mesh would be drawn whole into every cascade.
    void addWithoutShadow(const Mesh& mesh);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    // Moves and turns every mesh, in later draws. Scaling breaks the lighting, and
    // shadowCasters() stay where they were added.
    void setPlacement(const Mat4& newPlacement) { placement = newPlacement; }

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    // Of the next draw(). They must outlive every later one. Until set, cobbles are
    // an even grey, and asphalt and concrete have no grain.
    void setGroundTextures(const GroundTextures& textures)
    {
        shader.ground.show(textures);
        shader.cobbles.show(textures);
    }

    // Likewise. Until set, all asphalt is of middling age and has no tyre tracks.
    void setRoadWear(const RoadWearTextures& textures)
    {
        shader.ground.show(textures);
    }

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    // All but those from addWithoutShadow(). The vertices are MeshVertex. Holds
    // until the next add().
    std::span<const EACPModels::Blocks::GpuMesh> shadowCasters() const
    {
        return casters.meshes;
    }

    int meshCount() const { return casters.meshes.size() + others.meshes.size(); }
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    struct Uploaded
    {
        eacp::Vector<EACPModels::Blocks::GpuMesh> meshes;

        // One per mesh: its GroundCover::Metal starts here and goes on to the end.
        eacp::Vector<int> firstMetalIndices;

        // Those that have any.
        eacp::Vector<int> meshesWithMetal;
    };

    void uploadInto(Uploaded& uploaded, const Mesh& mesh);
    void drawVisible(eacp::GPU::RenderPass& pass,
                     const EACPModels::Blocks::Frustum& frustum,
                     const Uploaded& uploaded);
    void drawVisibleMetal(eacp::GPU::RenderPass& pass,
                          const EACPModels::Blocks::Frustum& frustum,
                          const Uploaded& uploaded);

    MeshShader shader;
    MetalShader metalShader;
    Mat4 placement;
    Uploaded casters;
    Uploaded others;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
