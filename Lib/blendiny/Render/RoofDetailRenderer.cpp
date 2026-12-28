#include "RoofDetailRenderer.h"

#include "SceneTarget.h"

#include <algorithm>
#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
constexpr auto indicesPerFace = 6;
constexpr auto facesOfJoinedParapet = 3;
constexpr auto facesOfOpenParapet = 5;

// The ends come last, so that joined parapets can leave them out.
GpuMesh uploadedRidge()
{
    auto vertices = eacp::Vector<ParapetVertex> {};
    auto indices = eacp::Vector<std::uint32_t> {};

    auto addFace = [&](const Vec3& normal, std::initializer_list<Vec3> corners)
    {
        auto first = (std::uint32_t) vertices.size();

        for (auto& corner: corners)
            vertices.add({corner, packedNormal(normal)});

        for (auto index: {0u, 1u, 2u, 0u, 2u, 3u})
            indices.add(first + index);
    };

    addFace({0.f, 0.f, -1.f},
            {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {1.f, 1.f, 0.f}, {0.f, 1.f, 0.f}});
    addFace({0.f, 0.f, 1.f},
            {{1.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 1.f, 1.f}, {1.f, 1.f, 1.f}});
    addFace({0.f, 1.f, 0.f},
            {{0.f, 1.f, 0.f}, {1.f, 1.f, 0.f}, {1.f, 1.f, 1.f}, {0.f, 1.f, 1.f}});
    addFace({-1.f, 0.f, 0.f},
            {{0.f, 0.f, 1.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 1.f, 1.f}});
    addFace({1.f, 0.f, 0.f},
            {{1.f, 0.f, 0.f}, {1.f, 0.f, 1.f}, {1.f, 1.f, 1.f}, {1.f, 1.f, 0.f}});

    return uploadMeshBytes(
        vertices.data(), (int) sizeof(ParapetVertex), vertices.size(), indices, {});
}

Bounds boundsAround(const eacp::Vector<ParapetInstance>& parapets)
{
    constexpr auto tallestParapet = 1.f;
    constexpr auto margin = Vec3 {parapetThickness, 0.f, parapetThickness};
    auto bounds = Bounds {};

    for (auto& parapet: parapets)
        for (auto end: {parapet.from, parapet.to})
        {
            auto foot = Vec3 {end.x, parapet.roofHeight, end.y};
            bounds.include(foot - margin);
            bounds.include(foot + margin + Vec3 {0.f, tallestParapet, 0.f});
        }

    return bounds;
}
} // namespace

bool isCloserThan(float distance, const Bounds& bounds, const Vec3& eye)
{
    auto nearest = max(min(eye, bounds.maximum), bounds.minimum);
    return length(nearest - eye) < distance;
}

RoofDetailRenderer::RoofDetailRenderer(int sampleCount)
    : ridge(uploadedRidge())
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    parapetShader.prepare(descriptor);
    tankShader.prepare(descriptor);
}

void RoofDetailRenderer::add(const RoofDetails& details)
{
    addParapets(details);
    addWaterTanks(details.waterTanks);
}

void RoofDetailRenderer::addParapets(const RoofDetails& details)
{
    auto instances = details.joinedParapets;

    for (auto& parapet: details.openParapets)
        instances.add(parapet);

    if (instances.empty())
        return;

    auto buffer = eacp::GPU::Device::shared().makeBuffer(instances);

    if (!buffer.isValid())
        return;

    heldBytes += buffer.size();
    parapets.add({.bounds = boundsAround(instances),
                  .instances = std::move(buffer),
                  .numJoined = details.joinedParapets.size(),
                  .numOpen = details.openParapets.size()});
}

void RoofDetailRenderer::addWaterTanks(const Mesh& mesh)
{
    auto uploaded = uploadMeshBytes(mesh.vertices.data(),
                                    (int) sizeof(MeshVertex),
                                    mesh.vertices.size(),
                                    mesh.indices,
                                    mesh.bounds);

    if (!uploaded.isValid())
        return;

    heldBytes += uploaded.vertices->size() + uploaded.indices->size();
    tanks.add(std::move(uploaded));
}

void RoofDetailRenderer::setLight(const Light& light)
{
    parapetShader.light.set(light);
    tankShader.light.set(light);
}

void RoofDetailRenderer::setShadow(ShadowCaster& caster)
{
    parapetShader.shadow.set(caster);
    tankShader.shadow.set(caster);
}

void RoofDetailRenderer::draw(eacp::GPU::RenderPass& pass,
                              const Mat4& viewProjection)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);
    drawn = {};

    parapetShader.viewProjection = viewProjection;
    parapetShader.eye = eye;
    pass.setPipeline(parapetShader.pipeline());
    pass.setUniforms(parapetShader);
    parapetShader.bindTextures(pass);
    drawParapets(pass, frustum, drawn);

    tankShader.viewProjection = viewProjection;
    pass.setPipeline(tankShader.pipeline());
    pass.setUniforms(tankShader);
    tankShader.bindTextures(pass);
    drawWaterTanks(pass, frustum);
}

void RoofDetailRenderer::prepareToCast(
    const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    parapetCaster.prepare(pipeline);
    tankCaster.prepare(pipeline);
}

void RoofDetailRenderer::cast(ShadowCascadePass& cascade)
{
    if (cascade.texelSize <= largestParapetShadowTexel)
    {
        parapetCaster.lightViewProjection = cascade.lightViewProjection;
        parapetCaster.eye = eye;
        cascade.pass.setPipeline(parapetCaster.pipeline());
        cascade.pass.setUniforms(parapetCaster);
        drawParapets(cascade.pass, cascade.frustum, cascade.counts);
    }

    if (cascade.texelSize <= largestTankShadowTexel)
        cascade.draw(tankCaster, tanks);
}

void RoofDetailRenderer::drawParapets(eacp::GPU::RenderPass& pass,
                                      const Frustum& frustum,
                                      DrawCounts& counts) const
{
    if (!ridge.isValid())
        return;

    pass.setVertexBuffer(*ridge.vertices);

    auto drawRun = [&](int numFaces, int first, int count)
    {
        if (count == 0)
            return;

        pass.drawIndexedInstanced(*ridge.indices,
                                  numFaces * indicesPerFace,
                                  count,
                                  ridge.indexFormat,
                                  0,
                                  first);
        counts.triangles += (std::int64_t) numFaces * 2 * count;
    };

    for (auto& tile: parapets)
    {
        if (!isCloserThan(farthestParapet, tile.bounds, eye)
            || !frustum.containsBox(tile.bounds))
            continue;

        pass.setVertexBuffer(tile.instances, parapetInstanceSlot);
        drawRun(facesOfJoinedParapet, 0, tile.numJoined);
        drawRun(facesOfOpenParapet, tile.numJoined, tile.numOpen);
        ++counts.meshes;
    }
}

void RoofDetailRenderer::drawWaterTanks(eacp::GPU::RenderPass& pass,
                                        const Frustum& frustum)
{
    for (auto& mesh: tanks)
    {
        if (!isCloserThan(farthestWaterTank, mesh.bounds, eye)
            || !frustum.containsBox(mesh.bounds))
            continue;

        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}
} // namespace blendiny::Render
