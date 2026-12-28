#include "WaterRenderer.h"

#include "SceneTarget.h"

#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

WaterRenderer::WaterRenderer(int sampleCount)
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;

    rivers.shader.prepare(descriptor);
    ponds.shader.prepare(descriptor);
}

void WaterRenderer::add(const Mesh& mesh)
{
    add(rivers, mesh);
}

void WaterRenderer::addPond(const Mesh& mesh)
{
    add(ponds, mesh);
}

void WaterRenderer::add(Waters& waters, const Mesh& mesh)
{
    auto uploaded = uploadMeshBytes(mesh.vertices.data(),
                                    (int) sizeof(MeshVertex),
                                    mesh.vertices.size(),
                                    mesh.indices,
                                    mesh.bounds);

    if (!uploaded.isValid())
        return;

    heldBytes += uploaded.vertices->size() + uploaded.indices->size();
    waters.meshes.add(std::move(uploaded));
}

void WaterRenderer::draw(eacp::GPU::RenderPass& pass,
                         const Mat4& viewProjection,
                         const Vec3& eye)
{
    drawn = {};
    draw(rivers, pass, viewProjection, eye);
    draw(ponds, pass, viewProjection, eye);
}

void WaterRenderer::draw(Waters& waters,
                         eacp::GPU::RenderPass& pass,
                         const Mat4& viewProjection,
                         const Vec3& eye)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    auto& shader = waters.shader;
    auto isReady = false;

    auto prepareOnce = [&]
    {
        if (std::exchange(isReady, true))
            return;

        shader.viewProjection = viewProjection;
        shader.eye = eye;
        shader.swell.set(waters.waves.swell, time);
        shader.chop.set(waters.waves.chop, time);
        pass.setPipeline(shader.pipeline());
        pass.setUniforms(shader);
        shader.bindTextures(pass);
    };

    for (const auto& mesh: waters.meshes)
    {
        if (!frustum.containsBox(mesh.bounds))
            continue;

        prepareOnce();
        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}

void WaterRenderer::setLight(const Light& light)
{
    rivers.shader.light.set(light);
    ponds.shader.light.set(light);
}

void WaterRenderer::setShadow(ShadowCaster& caster)
{
    rivers.shader.shadow.set(caster);
    ponds.shader.shadow.set(caster);
}

void WaterRenderer::setTime(float seconds)
{
    time = seconds;
}

void WaterRenderer::setWaves(const WaterWaves& newWaves)
{
    rivers.waves = newWaves;
}
} // namespace blendiny::Render
