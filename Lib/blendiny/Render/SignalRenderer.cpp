#include "SignalRenderer.h"

#include "RoofDetailRenderer.h"
#include "SceneTarget.h"

namespace blendiny::Render
{
using namespace EACPModels::Blocks;
using eacp::GPU::BufferUsage;
using Traffic::StreetAxis;

namespace
{
Bounds boundsOf(const SignalInstance& post)
{
    constexpr auto reach = MastArm::length + 0.5f;
    constexpr auto above = mastPoleTop + 0.5f;

    return {post.foot - Vec3 {reach, 0.f, reach},
            post.foot + Vec3 {reach, above, reach}};
}
} // namespace

SignalRenderer::SignalRenderer(int sampleCount)
    : SignalRenderer(sampleCount, makeSignalShapes())
{
}

SignalRenderer::SignalRenderer(int sampleCount, const SignalShapes& shapes)
    : indexCount(shapes.indices.size())
    , shapeVertices(eacp::GPU::Device::shared().makeBuffer(shapes.vertices))
    , shapeIndices(
          eacp::GPU::Device::shared().makeBuffer(shapes.indices, BufferUsage::Index))
{
    setLight(lightAt({}, 0.f));
    setPhase(Traffic::SignalPhase::CrosstownGreen);

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);
}

void SignalRenderer::setPosts(
    std::span<const std::span<const SignalInstance>> newTiles)
{
    auto instances = eacp::Vector<SignalInstance> {};
    tiles.clear();

    for (const auto& tilePosts: newTiles)
    {
        if (tilePosts.empty())
            continue;

        auto tile = Tile {.bounds = {},
                          .first = instances.size(),
                          .count = (int) tilePosts.size()};

        for (const auto& post: tilePosts)
        {
            tile.bounds.include(boundsOf(post));
            instances.add(post);
        }

        tiles.add(tile);
    }

    numPosts = instances.size();
    posts.reset();

    if (numPosts > 0)
        posts = eacp::GPU::Device::shared().makeBuffer(instances);
}

void SignalRenderer::setPhase(Traffic::SignalPhase phase)
{
    auto lampFor = [phase](StreetAxis axis)
    { return (std::uint32_t) signalLampOf(Traffic::lightFor(axis, phase)); };

    shader.crosstownLamp = lampFor(StreetAxis::Crosstown);
    shader.uptownLamp = lampFor(StreetAxis::Uptown);
}

void SignalRenderer::setEye(const Vec3& newEye)
{
    eye = newEye;
    shader.eye = newEye;
    caster.eye = newEye;
}

void SignalRenderer::setLight(const Light& light)
{
    shader.light.set(light);
}

void SignalRenderer::setShadow(ShadowCaster& shadowCaster)
{
    shader.shadow.set(shadowCaster);
}

void SignalRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    shader.viewProjection = viewProjection;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);

    drawn = drawPosts(
        pass,
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar));
}

void SignalRenderer::prepareToCast(
    const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);
}

void SignalRenderer::cast(ShadowCascadePass& cascade)
{
    if (cascade.texelSize > largestSignalShadowTexel)
        return;

    caster.lightViewProjection = cascade.lightViewProjection;
    cascade.pass.setPipeline(caster.pipeline());
    cascade.pass.setUniforms(caster);

    const auto counts = drawPosts(cascade.pass, cascade.frustum);
    cascade.counts.meshes += counts.drawCalls;
    cascade.counts.triangles += counts.triangles;
}

SignalDrawCounts SignalRenderer::drawPosts(eacp::GPU::RenderPass& pass,
                                           const Frustum& frustum) const
{
    auto counts = SignalDrawCounts {};

    if (!posts.has_value() || !posts->isValid())
        return counts;

    pass.setVertexBuffer(shapeVertices);
    pass.setVertexBuffer(*posts, signalInstanceSlot);

    auto drawRun = [&](int first, int count)
    {
        if (count == 0)
            return;

        pass.drawIndexedInstanced(shapeIndices,
                                  indexCount,
                                  count,
                                  eacp::GPU::IndexFormat::UInt32,
                                  0,
                                  first);
        ++counts.drawCalls;
        counts.posts += count;
        counts.triangles += (std::int64_t) indexCount / 3 * count;
    };

    auto joinedFirst = 0;
    auto joinedCount = 0;

    for (const auto& tile: tiles)
    {
        if (!isCloserThan(signalFadeEnd, tile.bounds, eye)
            || !frustum.containsBox(tile.bounds))
            continue;

        if (tile.first != joinedFirst + joinedCount)
        {
            drawRun(joinedFirst, joinedCount);
            joinedFirst = tile.first;
            joinedCount = 0;
        }

        joinedCount += tile.count;
    }

    drawRun(joinedFirst, joinedCount);
    return counts;
}

std::int64_t SignalRenderer::gpuBytes() const
{
    return shapeVertices.size() + shapeIndices.size()
           + (posts.has_value() ? posts->size() : 0);
}
} // namespace blendiny::Render
