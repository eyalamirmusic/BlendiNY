#include "CoverRenderer.h"

#include "SceneTarget.h"

#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

CoverRenderer::CoverRenderer(int sampleCount)
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.depthWrite = false;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);
}

void CoverRenderer::add(const CoverMesh& mesh)
{
    auto uploaded = uploadMeshBytes(mesh.vertices.data(),
                                    (int) sizeof(CoverVertex),
                                    mesh.vertices.size(),
                                    mesh.indices,
                                    mesh.bounds);

    if (!uploaded.isValid())
        return;

    heldBytes += uploaded.vertices->size() + uploaded.indices->size();
    meshes.add(std::move(uploaded));
}

void CoverRenderer::setPlates(const CoverPlateTexture& plates)
{
    shader.plates = plates.atlas;
    shader.plateSampler = plates.sampler;
    hasPlates = plates.atlas.isValid() && plates.sampler.isValid();
}

void CoverRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    drawn = {};

    if (!hasPlates)
        return;

    for (const auto& mesh: meshes)
    {
        if (!frustum.containsBox(mesh.bounds))
            continue;

        if (drawn.meshes == 0)
        {
            shader.viewProjection = viewProjection;
            pass.setPipeline(shader.pipeline());
            pass.setUniforms(shader);
            shader.bindTextures(pass);
        }

        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}
} // namespace blendiny::Render
