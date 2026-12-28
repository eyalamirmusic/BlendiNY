#pragma once

#include "ShadowCaster.h"
#include "SignalShader.h"

#include <optional>
#include <span>

namespace blendiny::Render
{
struct SignalDrawCounts
{
    int drawCalls = 0;

    // Sent to the GPU, which drops those that are too far away.
    int posts = 0;

    std::int64_t triangles = 0;
};

// Metres. A shadow map with larger texels than this cannot show a head's shadow.
inline constexpr auto largestSignalShadowTexel = 0.3f;

// Draws all traffic lights as instances of one shape. Main thread only.
class SignalRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit SignalRenderer(int sampleCount);

    // Replaces every signal and uploads them once. Tiles are culled whole, and
    // drawn in fewer calls when neighbours follow each other. The spans are not
    // needed afterwards.
    void setPosts(std::span<const std::span<const SignalInstance>> tiles);

    // What the lamps of the next draw() show. Until set, crosstown is green.
    void setPhase(Traffic::SignalPhase phase);

    // Of the next draw(), and of the shadows cast before it.
    void setEye(const Vec3& newEye);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void cast(ShadowCascadePass& cascade) override;

    // Of the last draw(), without the shadows.
    const SignalDrawCounts& lastDrawn() const { return drawn; }

    int postCount() const { return numPosts; }

    std::int64_t gpuBytes() const;

private:
    struct Tile
    {
        Bounds bounds;
        int first = 0;
        int count = 0;
    };

    SignalRenderer(int sampleCount, const SignalShapes& shapes);

    SignalDrawCounts drawPosts(eacp::GPU::RenderPass& pass,
                               const EACPModels::Blocks::Frustum& frustum) const;

    SignalShader shader;
    SignalCasterShader caster;
    int indexCount = 0;
    eacp::GPU::Buffer shapeVertices;
    eacp::GPU::Buffer shapeIndices;

    eacp::Vector<Tile> tiles;
    std::optional<eacp::GPU::Buffer> posts;
    int numPosts = 0;

    Vec3 eye;
    SignalDrawCounts drawn;
};
} // namespace blendiny::Render
