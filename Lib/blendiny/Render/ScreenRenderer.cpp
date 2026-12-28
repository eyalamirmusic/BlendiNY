#include "ScreenRenderer.h"

#include "SceneTarget.h"

#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

ScreenRenderer::ScreenRenderer(int sampleCount)
{
    setLight(lightAt({}, 0.f));
    setTime(0.f);

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);
}

void ScreenRenderer::add(const ScreenMesh& mesh)
{
    auto uploaded = uploadMeshBytes(mesh.vertices.data(),
                                    (int) sizeof(ScreenVertex),
                                    mesh.vertices.size(),
                                    mesh.indices,
                                    mesh.bounds);

    if (!uploaded.isValid())
        return;

    heldBytes += uploaded.vertices->size() + uploaded.indices->size();
    meshes.add(std::move(uploaded));
}

void ScreenRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    drawn = {};

    for (const auto& mesh: meshes)
    {
        if (!frustum.containsBox(mesh.bounds))
            continue;

        if (drawn.meshes == 0)
        {
            shader.viewProjection = viewProjection;
            pass.setPipeline(shader.pipeline());
            pass.setUniforms(shader);
        }

        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}
} // namespace blendiny::Render
