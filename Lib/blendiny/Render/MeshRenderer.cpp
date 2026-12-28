#include "MeshRenderer.h"

#include "GroundCover.h"
#include "SceneTarget.h"

#include <algorithm>
#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
bool isMetalVertex(const MeshVertex& vertex)
{
    return vertex.colour.values[3] == (std::uint8_t) GroundCover::Metal;
}

struct SortedIndices
{
    eacp::Vector<std::uint32_t> indices;
    int firstMetal = 0;
};

SortedIndices withMetalLast(const Mesh& mesh)
{
    if (std::ranges::none_of(mesh.vertices, isMetalVertex))
        return {mesh.indices, mesh.indices.size()};

    auto sorted = SortedIndices {};
    sorted.indices.reserve(mesh.indices.size());

    auto addTriangles = [&](bool ofMetal)
    {
        for (auto first = 0; first < mesh.indices.size(); first += 3)
            if (isMetalVertex(mesh.vertices[(int) mesh.indices[first]]) == ofMetal)
                for (auto corner = 0; corner < 3; ++corner)
                    sorted.indices.add(mesh.indices[first + corner]);
    };

    addTriangles(false);
    sorted.firstMetal = sorted.indices.size();
    addTriangles(true);
    return sorted;
}
} // namespace

MeshRenderer::MeshRenderer(int sampleCount)
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    shader.prepare(descriptor);
    metalShader.prepare(descriptor);
}

void MeshRenderer::add(const Mesh& mesh)
{
    uploadInto(casters, mesh);
}

void MeshRenderer::addWithoutShadow(const Mesh& mesh)
{
    uploadInto(others, mesh);
}

void MeshRenderer::uploadInto(Uploaded& uploaded, const Mesh& mesh)
{
    auto sorted = withMetalLast(mesh);
    auto gpuMesh = uploadMeshBytes(mesh.vertices.data(),
                                   (int) sizeof(MeshVertex),
                                   mesh.vertices.size(),
                                   sorted.indices,
                                   mesh.bounds);

    if (!gpuMesh.isValid())
        return;

    if (sorted.firstMetal < sorted.indices.size())
        uploaded.meshesWithMetal.add(uploaded.meshes.size());

    heldBytes += gpuMesh.vertices->size() + gpuMesh.indices->size();
    uploaded.meshes.add(std::move(gpuMesh));
    uploaded.firstMetalIndices.add(sorted.firstMetal);
}

void MeshRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    const auto frustum = Frustum::fromViewProjection(viewProjection * placement,
                                                     FrustumPlanes::SidesNearAndFar);

    drawn = {};
    shader.viewProjection = viewProjection;
    shader.placement = placement;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);

    drawVisible(pass, frustum, casters);
    drawVisible(pass, frustum, others);

    if (casters.meshesWithMetal.empty() && others.meshesWithMetal.empty())
        return;

    metalShader.viewProjection = viewProjection;
    metalShader.placement = placement;
    pass.setPipeline(metalShader.pipeline());
    pass.setUniforms(metalShader);
    metalShader.bindTextures(pass);

    drawVisibleMetal(pass, frustum, casters);
    drawVisibleMetal(pass, frustum, others);
}

void MeshRenderer::drawVisible(eacp::GPU::RenderPass& pass,
                               const Frustum& frustum,
                               const Uploaded& uploaded)
{
    for (auto index = 0; index < uploaded.meshes.size(); ++index)
    {
        auto& mesh = uploaded.meshes[index];

        if (!frustum.containsBox(mesh.bounds))
            continue;

        if (auto indexCount = uploaded.firstMetalIndices[index]; indexCount > 0)
        {
            pass.setVertexBuffer(*mesh.vertices);
            pass.drawIndexed(*mesh.indices, indexCount, mesh.indexFormat);
        }

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}

void MeshRenderer::drawVisibleMetal(eacp::GPU::RenderPass& pass,
                                    const Frustum& frustum,
                                    const Uploaded& uploaded)
{
    for (auto index: uploaded.meshesWithMetal)
    {
        auto& mesh = uploaded.meshes[index];

        if (!frustum.containsBox(mesh.bounds))
            continue;

        auto firstIndex = uploaded.firstMetalIndices[index];
        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices,
                         mesh.indexCount - firstIndex,
                         mesh.indexFormat,
                         firstIndex);
    }
}

void MeshRenderer::setLight(const Light& light)
{
    shader.light.set(light);
    metalShader.light.set(light);
}

void MeshRenderer::setShadow(ShadowCaster& caster)
{
    shader.shadow.set(caster);
    metalShader.shadow.set(caster);
}
} // namespace blendiny::Render
