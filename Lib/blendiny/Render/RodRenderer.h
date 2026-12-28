#pragma once

#include "RodShader.h"
#include "ShadowCaster.h"

#include <span>

namespace blendiny::Render
{
struct RodDrawCounts
{
    int drawCalls = 0;

    // Sent to the GPU, twice where a group needs both parts drawn.
    int rods = 0;

    std::int64_t triangles = 0;
};

// Metres. Thinner rods cast no shadow, nor do rods thinner than a shadow map's
// texels.
inline constexpr auto thinnestCastingRod = 0.3f;

// Draws thin rods at any distance without gaps: a rod thinner than a pixel is a
// pixel wide and lets through as much as its true thickness does. Main thread only.
class RodRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit RodRenderer(int sampleCount);

    // One group, which is culled as a whole: cut long structures into several. Rods
    // without a length are left out. `rods` is not needed afterwards.
    void add(std::span<const Rod> rods);

    // The parts of rods that are a pixel thick or thicker, which write depth. Call
    // among the other solid things. The pass must come from
    // SceneTarget::beginPass(), and the projection from Mat4::perspectiveReversedZ.
    // `imageSize` is in pixels.
    void drawSolid(eacp::GPU::RenderPass& pass,
                   const Mat4& viewProjection,
                   const Vec3& eye,
                   const Vec2& imageSize);

    // The other parts, blended over what is behind them. Call in the same pass with
    // the same view, after everything else that can be behind a rod: water and sky.
    void drawThin(eacp::GPU::RenderPass& pass,
                  const Mat4& viewProjection,
                  const Vec3& eye,
                  const Vec2& imageSize);

    // Of the next draws. Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draws, after the caster's own draw() in the same frame. Until set,
    // nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void cast(ShadowCascadePass& cascade) override;

    // Of the last drawSolid() and of the last drawThin().
    const RodDrawCounts& lastDrawnSolid() const { return drawnSolid; }
    const RodDrawCounts& lastDrawnThin() const { return drawnThin; }

    int rodCount() const { return numRods; }

    std::int64_t gpuBytes() const;

private:
    struct Group
    {
        Bounds bounds;

        // Metres, at any distance.
        float thinnest = 0.f;
        float thickest = 0.f;

        // First those that stay at every distance, from thick to thin.
        eacp::GPU::Buffer instances;
        int numRods = 0;
        int numStaying = 0;

        // Metres, of the first instances.
        eacp::Vector<float> castingThicknesses;
    };

    RodDrawCounts drawPart(eacp::GPU::RenderPass& pass,
                           RodPart part,
                           const Mat4& viewProjection,
                           const Vec3& eye,
                           const Vec2& imageSize);
    void drawRods(eacp::GPU::RenderPass& pass, const Group& group, int count) const;

    RodShader solidShader {RodPart::Solid};
    RodShader thinShader {RodPart::Thin};
    RodCasterShader caster;
    EACPModels::Blocks::GpuMesh sides;
    eacp::Vector<Group> groups;
    int numRods = 0;
    RodDrawCounts drawnSolid;
    RodDrawCounts drawnThin;
};
} // namespace blendiny::Render
