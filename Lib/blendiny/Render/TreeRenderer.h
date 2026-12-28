#pragma once

#include "ShadowCaster.h"
#include "TreeShader.h"

#include <eacp/GPU/Buffer/StreamingBuffers.h>

#include <cstddef>
#include <optional>
#include <span>

namespace blendiny::Render
{
using eacp::Maths::Mat4;

struct TreeTemplate
{
    // `shade` and `place` are from 0 to 1. Returns the vertex's index.
    std::uint32_t addVertex(const Vec3& position,
                            const Vec3& unitNormal,
                            float shade,
                            bool isLeaf,
                            const eacp::Maths::Vec2& place = {});

    eacp::Vector<TreeVertex> vertices;

    // Counter-clockwise seen from outside.
    eacp::Vector<std::uint32_t> indices;
};

// The leaves on a card. Coverage and then tone in two bytes for each texel, where
// a tone of 128 leaves the colour alone.
struct LeafImage
{
    // Of the first level, in texels. The levels follow each other in `bytes`, down
    // to a single texel.
    int size = 0;
    int numLevels = 0;
    eacp::Vector<std::uint8_t> bytes;
};

struct TreeForm
{
    TreeTemplate nearTemplate;
    TreeTemplate farTemplate;

    // Seen from both sides, unlike the others. When empty, trees up close show the
    // near template.
    TreeTemplate closeTemplate;
    LeafImage leafImage;
};

struct TreeDrawCounts
{
    int tiles = 0;
    int drawCalls = 0;

    // Sent to the GPU, which drops those that belong to the other template. A
    // tile the change passes through counts as both.
    int nearTrees = 0;
    int farTrees = 0;

    // Also counted as near.
    int closeTrees = 0;
    std::int64_t triangles = 0;
};

// Metres. Shadow maps with larger texels take the far templates, whose outline is
// close to the near ones', and with still larger ones no trees at all.
inline constexpr auto largestNearTreeShadowTexel = 0.2f;
inline constexpr auto largestTreeShadowTexel = 2.5f;

// The template that every tree casts, whichever is drawn, or none. Where that is
// Near, trees up close cast their Close one instead.
std::optional<TreeDetail> treeShadowDetail(float texelSize);

// Main thread only.
class TreeRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into. None of `forms` is needed
    // afterwards.
    TreeRenderer(int sampleCount, std::span<const TreeForm> forms);

    // Replaces every tree. A tile is an array of TreeInstance, or of any type laid
    // out alike, as bytes; its trees may be in any order, but each form must be one
    // the constructor was given. Tiles are culled whole, and drawn in fewer calls
    // when neighbours follow each other. The bytes are not needed afterwards.
    void setTiles(std::span<const std::span<const std::byte>> tiles);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ. `eye` chooses the templates.
    void draw(eacp::GPU::RenderPass& pass,
              const Mat4& viewProjection,
              const Vec3& eye);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& shadowCaster);

    // Before the caster's draw(). Until set, no tree casts its close template.
    void setShadowEye(const Vec3& eye) { shadowEye = eye; }

    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void cast(ShadowCascadePass& cascade) override;

    // Of the last draw().
    const TreeDrawCounts& lastDrawn() const { return drawn; }

    int treeCount() const { return trees.size(); }
    std::int64_t gpuBytes() const;

private:
    struct Form
    {
        bool hasCloseTemplate() const { return closeMesh.isValid(); }
        const EACPModels::Blocks::GpuMesh& meshFor(TreeDetail detail) const;
        Bounds boundsOf(const TreeInstance& tree) const;

        EACPModels::Blocks::GpuMesh nearMesh;
        EACPModels::Blocks::GpuMesh farMesh;
        EACPModels::Blocks::GpuMesh closeMesh {};
        std::optional<eacp::GPU::Texture> leafImage {};
        std::int64_t leafImageBytes = 0;
        CrownShape crown;

        // Of every template, from the trunk's axis.
        float radius = 0.f;
        float lowest = 0.f;
        float highest = 0.f;
    };

    struct Run
    {
        int first = 0;
        int count = 0;
    };

    struct Tile
    {
        Bounds bounds;

        // One per form.
        eacp::Vector<Run> runs;
    };

    struct RunCounts
    {
        int trees = 0;
        int drawCalls = 0;
        std::int64_t triangles = 0;
    };

    static Form uploadedForm(const TreeForm& form);
    void findTilesInView(const Mat4& viewProjection, const Vec3& eye);
    void drawDetail(eacp::GPU::RenderPass& pass,
                    TreeDetail detail,
                    const eacp::Vector<int>& tileIndices);
    void drawClose(eacp::GPU::RenderPass& pass,
                   const Mat4& viewProjection,
                   const Vec3& eye);

    // `useForm` readies the program before the draws of each form.
    template <typename UseForm>
    RunCounts drawTiles(eacp::GPU::RenderPass& pass,
                        TreeDetail detail,
                        const eacp::Vector<int>& tileIndices,
                        const UseForm& useForm) const;

    template <typename IsClose>
    void collectClose(const EACPModels::Blocks::Frustum& frustum,
                      const eacp::Vector<int>& tileIndices,
                      const IsClose& isClose);

    template <typename Shader>
    RunCounts drawCollected(eacp::GPU::RenderPass& pass, Shader& shaderToUse);

    static void drawRun(eacp::GPU::RenderPass& pass,
                        const EACPModels::Blocks::GpuMesh& mesh,
                        const Run& run,
                        RunCounts& counts);

    TreeShader shader;
    TreeShader cardShader;
    TreeCasterShader caster {TreeLeaves::Solid};
    TreeCasterShader cardCaster {TreeLeaves::Cards};
    eacp::Vector<Form> forms;
    eacp::Vector<Tile> tiles;

    // What `instances` holds: the trees of each form in turn, tile by tile.
    eacp::Vector<TreeInstance> trees;
    std::optional<eacp::GPU::Buffer> instances;
    std::optional<Vec3> shadowEye;

    // One per form, from collectClose().
    eacp::Vector<eacp::Vector<TreeInstance>> closeTrees;
    eacp::GPU::StreamingBuffers closeInstances {eacp::GPU::BufferUsage::Vertex};

    eacp::Vector<int> nearTiles;
    eacp::Vector<int> farTiles;
    eacp::Vector<int> castingTiles;
    TreeDrawCounts drawn;
};
} // namespace blendiny::Render
