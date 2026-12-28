#include "RoadPaintRenderer.h"

#include "SceneTarget.h"

#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
float distanceBetween(const Vec3& point, const Bounds& box)
{
    auto nearest = min(max(point, box.minimum), box.maximum);
    return length(point - nearest);
}

GpuMesh uploadedQuad()
{
    using eacp::GPU::UNorm8x4;

    auto vertices =
        eacp::Vector<RoadPaintVertex> {{UNorm8x4::fromFloats(1.f, 0.f, 0.f, 0.f)},
                                       {UNorm8x4::fromFloats(0.f, 1.f, 0.f, 0.f)},
                                       {UNorm8x4::fromFloats(0.f, 0.f, 1.f, 0.f)},
                                       {UNorm8x4::fromFloats(0.f, 0.f, 0.f, 1.f)}};
    auto indices = eacp::Vector<std::uint32_t> {0u, 1u, 2u, 0u, 2u, 3u};

    return uploadMeshBytes(vertices.data(),
                           (int) sizeof(RoadPaintVertex),
                           vertices.size(),
                           indices,
                           {});
}

eacp::GPU::Texture uploadedSymbols()
{
    const auto descriptor =
        eacp::GPU::TextureDescriptor {.width = roadPaintSymbolPixels,
                                      .height = roadPaintSymbolPixels,
                                      .format = eacp::GPU::TextureFormat::R8Unorm,
                                      .mipmapped = true,
                                      .kind = eacp::GPU::TextureType::TwoDArray,
                                      .arrayLength = numRoadPaintSymbols};

    return eacp::GPU::Device::shared().makeTexture(descriptor,
                                                   roadPaintSymbolImages().data());
}

eacp::GPU::Sampler samplerForGrazingViews()
{
    auto descriptor = eacp::GPU::SamplerDescriptor {};
    descriptor.minFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.magFilter = eacp::GPU::SamplerFilter::Linear;
    descriptor.mipFilter = eacp::GPU::SamplerMipFilter::Linear;
    descriptor.maxAnisotropy = 16;

    return eacp::GPU::Device::shared().makeSampler(descriptor);
}
} // namespace

RoadPaintRenderer::RoadPaintRenderer(int sampleCount)
    : symbols(uploadedSymbols())
    , quad(uploadedQuad())
{
    setLight(lightAt({}, 0.f));
    shader.symbolSampler = samplerForGrazingViews();

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.blendMode = eacp::GPU::BlendMode::AlphaBlend;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.depthWrite = false;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);
}

void RoadPaintRenderer::add(const RoadPaintMesh& mesh)
{
    if (mesh.pieces.empty())
        return;

    auto buffer = eacp::GPU::Device::shared().makeBuffer(mesh.pieces);

    if (!buffer.isValid())
        return;

    heldBytes += buffer.size();
    meshes.add({.bounds = mesh.bounds,
                .pieces = std::move(buffer),
                .numPieces = mesh.pieces.size()});
}

void RoadPaintRenderer::draw(eacp::GPU::RenderPass& pass,
                             const Mat4& viewProjection,
                             const Vec3& eye,
                             const eacp::Maths::Vec2& imageSize)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    drawn = {};

    if (!quad.isValid() || !symbols.isValid())
        return;

    shader.viewProjection = viewProjection;
    shader.eye = eye;
    shader.imageSize = imageSize;
    shader.symbols = symbols;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);
    pass.setVertexBuffer(*quad.vertices);

    for (const auto& mesh: meshes)
    {
        if (distanceBetween(eye, mesh.bounds) >= farthestPaint
            || !frustum.containsBox(mesh.bounds))
            continue;

        pass.setVertexBuffer(mesh.pieces, roadPaintInstanceSlot);
        pass.drawIndexedInstanced(
            *quad.indices, quad.indexCount, mesh.numPieces, quad.indexFormat);

        ++drawn.meshes;
        drawn.triangles += (std::int64_t) mesh.numPieces * quad.indexCount / 3;
    }
}

void RoadPaintRenderer::setLight(const Light& light)
{
    shader.light.set(light);
}
} // namespace blendiny::Render
