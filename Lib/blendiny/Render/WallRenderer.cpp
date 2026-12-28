#include "WallRenderer.h"

#include "SceneTarget.h"

#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
// Homogeneous, so that it also holds for a view without perspective: w is 0 then
// and the rest points towards the eye.
eacp::Maths::Vec4 eyeOf(const Mat4& viewProjection)
{
    struct Row
    {
        Vec3 direction;
        float offset;
    };

    auto row = [&](int index)
    {
        return Row {{viewProjection.at(0, index),
                     viewProjection.at(1, index),
                     viewProjection.at(2, index)},
                    viewProjection.at(3, index)};
    };

    const auto x = row(0);
    const auto y = row(1);
    const auto w = row(3);

    const auto eye = cross(y.direction, w.direction) * x.offset
                     - cross(x.direction, w.direction) * y.offset
                     + cross(x.direction, y.direction) * w.offset;
    const auto scale = -dot(cross(x.direction, y.direction), w.direction);

    if (scale == 0.f)
        return {eye.x, eye.y, eye.z, 0.f};

    return {eye.x / scale, eye.y / scale, eye.z / scale, 1.f};
}
} // namespace

WallRenderer::WallRenderer(int sampleCount, WallColours colours)
    : shader(colours)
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
}

void WallRenderer::add(const WallMesh& mesh)
{
    using eacp::GPU::BufferUsage;

    auto uploaded = uploadMeshBytes(mesh.vertices.data(),
                                    (int) sizeof(WallVertex),
                                    mesh.vertices.size(),
                                    mesh.indices,
                                    mesh.bounds);

    if (!uploaded.isValid())
        return;

    auto& device = eacp::GPU::Device::shared();
    auto tables = Records {device.makeBuffer(mesh.walls, BufferUsage::Storage),
                           device.makeBuffer(mesh.buildings, BufferUsage::Storage)};

    heldBytes += uploaded.vertices->size() + uploaded.indices->size()
                 + tables.walls.size() + tables.buildings.size();
    meshes.add(std::move(uploaded));
    records.add(std::move(tables));
}

void WallRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    drawn = {};
    shader.viewProjection = viewProjection;
    shader.eye = eyeOf(viewProjection);
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);

    for (auto index = 0; index < meshes.size(); ++index)
    {
        const auto& mesh = meshes[index];

        if (!frustum.containsBox(mesh.bounds))
            continue;

        pass.setVertexStorageBuffer(records[index].walls, shader.walls.slot);
        pass.setVertexStorageBuffer(records[index].buildings, shader.buildings.slot);
        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++drawn.meshes;
        drawn.triangles += mesh.indexCount / 3;
    }
}

void WallRenderer::setLight(const Light& light)
{
    shader.light.set(light);
}
} // namespace blendiny::Render
