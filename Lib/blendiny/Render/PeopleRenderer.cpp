#include "PeopleRenderer.h"

#include "SceneTarget.h"

namespace blendiny::Render
{
using namespace EACPModels::Blocks;
using eacp::GPU::BufferUsage;
using eacp::GPU::Device;

namespace
{
// Of the tallest person in the longest stride, however they are turned.
Bounds boundsOf(const PersonInstance& person)
{
    constexpr auto reach = 1.1f;
    constexpr auto below = 0.1f;
    constexpr auto above = 2.f;

    return {person.position - Vec3 {reach, below, reach},
            person.position + Vec3 {reach, above, reach}};
}

template <typename Element>
eacp::GPU::BufferRange written(eacp::GPU::StreamingBuffers& buffers,
                               const eacp::Vector<Element>& elements)
{
    return buffers.write(elements.data(),
                         (std::int64_t) elements.size()
                             * (std::int64_t) sizeof(Element));
}
} // namespace

PeopleRenderer::BodyBuffers::BodyBuffers(const PersonBody& body)
    : indexCount(body.indices.size())
    , vertices(Device::shared().makeBuffer(body.vertices))
    , indices(Device::shared().makeBuffer(body.indices, BufferUsage::Index))
{
}

PeopleRenderer::PeopleRenderer(int sampleCount)
{
    for (auto index = 0; index < numPersonBodies; ++index)
        bodies.createNew(makePersonBody(PersonBodyKind::at(index)));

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

void PeopleRenderer::setPeople(
    std::span<const Pedestrians::PedestrianAppearance> newPeople, const Vec3& eye)
{
    people.clear();
    uploadedFrame.reset();

    for (const auto& person: newPeople)
        people.add(person, eye);
}

void PeopleRenderer::setLight(const Light& light)
{
    shader.light.set(light);
}

void PeopleRenderer::setShadow(ShadowCaster& shadowCaster)
{
    shader.shadow.set(shadowCaster);
}

void PeopleRenderer::draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection)
{
    drawn = {};

    if (!findInView(Frustum::fromViewProjection(viewProjection,
                                                FrustumPlanes::SidesNearAndFar)))
        return;

    uploadForThisFrame();
    shader.viewProjection = viewProjection;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);
    pass.setVertexStorageBuffer(bones, shader.people.bones.slot);
    pass.setVertexStorageBuffer(colours, shader.colours.slot);
    drawn = drawInView(pass);
}

void PeopleRenderer::prepareToCast(
    const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);
}

void PeopleRenderer::cast(ShadowCascadePass& cascade)
{
    if (cascade.texelSize > largestPersonShadowTexel)
        return;

    if (!findInView(cascade.frustum))
        return;

    uploadForThisFrame();
    caster.lightViewProjection = cascade.lightViewProjection;
    cascade.pass.setPipeline(caster.pipeline());
    cascade.pass.setUniforms(caster);
    cascade.pass.setVertexStorageBuffer(bones, caster.people.bones.slot);

    const auto counts = drawInView(cascade.pass);
    cascade.counts.meshes += counts.drawCalls;
    cascade.counts.triangles += counts.triangles;
}

void PeopleRenderer::uploadForThisFrame()
{
    const auto frame = Device::shared().frameIndex();

    if (uploadedFrame == frame)
        return;

    bones = written(storage, people.bones);
    colours = written(storage, people.colours);
    uploadedFrame = frame;
}

bool PeopleRenderer::findInView(const Frustum& frustum)
{
    auto isAnyoneInView = false;

    for (auto& sameBody: inView)
        sameBody.clear();

    for (auto index = 0; index < people.size(); ++index)
    {
        const auto& person = people.instances[index];

        if (frustum.containsBox(boundsOf(person)))
        {
            inView[people.bodies[index].index()].add(person);
            isAnyoneInView = true;
        }
    }

    return isAnyoneInView;
}

PeopleDrawCounts PeopleRenderer::drawInView(eacp::GPU::RenderPass& pass)
{
    auto counts = PeopleDrawCounts {};

    for (auto index = 0; index < numPersonBodies; ++index)
    {
        const auto& sameBody = inView[index];

        if (sameBody.empty())
            continue;

        const auto& body = *bodies[index];
        pass.setVertexBuffer(body.vertices);
        pass.setVertexBuffer(written(instances, sameBody), personInstanceSlot);
        pass.drawIndexedInstanced(body.indices, body.indexCount, sameBody.size());

        ++counts.drawCalls;
        counts.people += sameBody.size();
        counts.triangles += (std::int64_t) body.indexCount / 3 * sameBody.size();
    }

    return counts;
}

std::int64_t PeopleRenderer::gpuBytes() const
{
    auto bytes = std::int64_t {0};

    for (const auto& body: bodies)
        bytes += body->vertices.size() + body->indices.size();

    return bytes;
}
} // namespace blendiny::Render
