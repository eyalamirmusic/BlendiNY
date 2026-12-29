#include "StreetObjectRenderer.h"

#include "RoofDetailRenderer.h"
#include "SceneTarget.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;
using eacp::GPU::BufferUsage;

namespace
{
// However it is turned, and on any slope.
Bounds boundsOf(const StreetObject& object, const StreetObjectPart& part)
{
    const auto& low = part.bounds.minimum;
    const auto& high = part.bounds.maximum;
    const auto reach =
        std::hypot(std::max(-low.x, high.x), std::max(-low.z, high.z));
    const auto tilt = std::abs(object.slopeAlongX) + std::abs(object.slopeAlongZ);
    const auto rise = tilt * reach;

    return {object.foot + Vec3 {-reach, low.y - rise, -reach},
            object.foot + Vec3 {reach, high.y + rise, reach}};
}

StreetObjectInstance instanceOf(const StreetObject& object,
                                const StreetObjectPart& part)
{
    const auto tint = Color::fromRGB(object.tint);

    return {.foot = object.foot,
            .yawFadeEndAndSlope = eacp::GPU::Float16x4::from(
                object.yaw, part.fadeEnd(), object.slopeAlongX, object.slopeAlongZ),
            .tint = eacp::GPU::UNorm8x4::fromFloats(tint.r, tint.g, tint.b, 1.f)};
}
} // namespace

StreetObjectRenderer::StreetObjectRenderer(int sampleCount)
    : StreetObjectRenderer(sampleCount, makeStreetObjectShapes())
{
}

StreetObjectRenderer::StreetObjectRenderer(int sampleCount,
                                           const StreetObjectShapes& shapes)
    : shapeVertices(eacp::GPU::Device::shared().makeBuffer(shapes.vertices))
    , shapeIndices(
          eacp::GPU::Device::shared().makeBuffer(shapes.indices, BufferUsage::Index))
{
    for (auto index = 0; index < numStreetObjectShapes; ++index)
        shapeGroups[(std::size_t) index].part = shapes[(StreetObjectShape) index];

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

void StreetObjectRenderer::setObjects(
    std::span<const eacp::Vector<StreetObject>> tiles)
{
    auto instances = eacp::Vector<StreetObjectInstance> {};

    for (auto index = 0; index < numStreetObjectShapes; ++index)
    {
        auto& [part, groups] = shapeGroups[(std::size_t) index];
        groups.clear();

        for (const auto& tile: tiles)
        {
            auto group = Group {.bounds = {}, .first = instances.size()};

            for (const auto& object: tile)
            {
                if (object.shape != (StreetObjectShape) index)
                    continue;

                group.bounds.include(boundsOf(object, part));
                instances.add(instanceOf(object, part));
            }

            group.count = instances.size() - group.first;

            if (group.count > 0)
                groups.add(group);
        }
    }

    numObjects = instances.size();
    objects.reset();

    if (numObjects > 0)
        objects = eacp::GPU::Device::shared().makeBuffer(instances);
}

void StreetObjectRenderer::setEye(const Vec3& newEye)
{
    eye = newEye;
    shader.eye = newEye;
    caster.eye = newEye;
}

void StreetObjectRenderer::setLight(const Light& light)
{
    shader.light.set(light);
}

void StreetObjectRenderer::setShadow(ShadowCaster& shadowCaster)
{
    shader.shadow.set(shadowCaster);
}

void StreetObjectRenderer::draw(eacp::GPU::RenderPass& pass,
                                const Mat4& viewProjection)
{
    drawn = {};
    pass.setPipeline(shader.pipeline());

    if (!bindBuffers(pass))
        return;

    shader.viewProjection = viewProjection;
    pass.setUniforms(shader);
    shader.bindTextures(pass);

    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);

    for (const auto& shape: shapeGroups)
        drawShape(pass, shape, frustum, drawn);
}

void StreetObjectRenderer::prepareToCast(
    const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);
}

void StreetObjectRenderer::cast(ShadowCascadePass& cascade)
{
    cascade.pass.setPipeline(caster.pipeline());

    if (!bindBuffers(cascade.pass))
        return;

    caster.lightViewProjection = cascade.lightViewProjection;
    cascade.pass.setUniforms(caster);

    auto counts = StreetObjectDrawCounts {};

    for (const auto& shape: shapeGroups)
        if (cascade.texelSize <= shape.part.largestShadowTexel())
            drawShape(cascade.pass, shape, cascade.frustum, counts);

    cascade.counts.meshes += counts.drawCalls;
    cascade.counts.triangles += counts.triangles;
}

bool StreetObjectRenderer::bindBuffers(eacp::GPU::RenderPass& pass) const
{
    if (!objects.has_value() || !objects->isValid())
        return false;

    pass.setVertexBuffer(shapeVertices);
    pass.setVertexBuffer(*objects, streetObjectInstanceSlot);
    return true;
}

void StreetObjectRenderer::drawShape(eacp::GPU::RenderPass& pass,
                                     const ShapeGroups& shape,
                                     const Frustum& frustum,
                                     StreetObjectDrawCounts& counts) const
{
    const auto& part = shape.part;
    const auto fadeEnd = part.fadeEnd();

    auto drawRun = [&](int first, int count)
    {
        if (count == 0)
            return;

        pass.drawIndexedInstanced(shapeIndices,
                                  part.indexCount,
                                  count,
                                  eacp::GPU::IndexFormat::UInt32,
                                  part.firstIndex,
                                  first);
        ++counts.drawCalls;
        counts.objects += count;
        counts.triangles += (std::int64_t) part.indexCount / 3 * count;
    };

    auto joinedFirst = 0;
    auto joinedCount = 0;

    for (const auto& group: shape.groups)
    {
        if (!isCloserThan(fadeEnd, group.bounds, eye)
            || !frustum.containsBox(group.bounds))
            continue;

        if (group.first != joinedFirst + joinedCount)
        {
            drawRun(joinedFirst, joinedCount);
            joinedFirst = group.first;
            joinedCount = 0;
        }

        joinedCount += group.count;
    }

    drawRun(joinedFirst, joinedCount);
}

std::int64_t StreetObjectRenderer::gpuBytes() const
{
    return shapeVertices.size() + shapeIndices.size()
           + (objects.has_value() ? objects->size() : 0);
}
} // namespace blendiny::Render
