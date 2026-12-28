#include "RodRenderer.h"

#include "RoofDetailRenderer.h"
#include "SceneTarget.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
constexpr auto trianglesPerRod = 2 * rodSides;

RodVertex rodVertexAt(int side, int corner, float end)
{
    constexpr auto pi = std::numbers::pi_v<float>;
    constexpr auto quarterTurn = pi / 2.f;
    constexpr auto toCorner = std::numbers::sqrt2_v<float>;

    const auto edge = (float) (side + corner);
    const auto roundAngle = edge * pi / (float) rodSides;
    const auto squareAngle = (edge - 0.5f) * quarterTurn;
    const auto normalAngle = (float) side * quarterTurn;

    return {.roundPlace = {std::cos(roundAngle), std::sin(roundAngle)},
            .squarePlace =
                Vec2 {std::cos(squareAngle), std::sin(squareAngle)} * toCorner,
            .squareNormal = {std::cos(normalAngle), std::sin(normalAngle)},
            .end = end};
}

GpuMesh uploadedRodSides()
{
    auto vertices = eacp::Vector<RodVertex> {};
    auto indices = eacp::Vector<std::uint32_t> {};

    for (auto side = 0; side < rodSides; ++side)
    {
        const auto first = (std::uint32_t) vertices.size();
        vertices.add(rodVertexAt(side, 0, 0.f));
        vertices.add(rodVertexAt(side, 1, 0.f));
        vertices.add(rodVertexAt(side, 1, 1.f));
        vertices.add(rodVertexAt(side, 0, 1.f));

        for (auto index: {0u, 1u, 2u, 0u, 2u, 3u})
            indices.add(first + index);
    }

    return uploadMeshBytes(
        vertices.data(), (int) sizeof(RodVertex), vertices.size(), indices, {});
}

bool staysAtEveryDistance(const Rod& rod)
{
    return rod.farThickness.value_or(rod.thickness) > 0.f;
}

bool isDrawnBefore(const Rod& first, const Rod& second)
{
    if (staysAtEveryDistance(first) != staysAtEveryDistance(second))
        return staysAtEveryDistance(first);

    return first.thickness > second.thickness;
}

struct DepthRange
{
    float nearest = std::numeric_limits<float>::max();
    float farthest = std::numeric_limits<float>::lowest();
};

// Metres along the view axis.
DepthRange depthRangeOf(const Bounds& bounds, const Mat4& viewProjection)
{
    auto range = DepthRange {};

    for (auto x: {bounds.minimum.x, bounds.maximum.x})
        for (auto y: {bounds.minimum.y, bounds.maximum.y})
            for (auto z: {bounds.minimum.z, bounds.maximum.z})
            {
                const auto depth =
                    (viewProjection * eacp::Maths::Vec4 {x, y, z, 1.f}).w;
                range.nearest = std::min(range.nearest, depth);
                range.farthest = std::max(range.farthest, depth);
            }

    return range;
}

float pixelSizeAtOneMetre(const Mat4& viewProjection, float imageHeight)
{
    const auto zoom = length(Vec3 {
        viewProjection.at(0, 1), viewProjection.at(1, 1), viewProjection.at(2, 1)});

    return 2.f / (zoom * imageHeight);
}
} // namespace

RodRenderer::RodRenderer(int sampleCount)
    : sides(uploadedRodSides())
{
    setLight(lightAt({}, 0.f));

    auto descriptor = eacp::GPU::RenderPipelineDescriptor {};
    descriptor.colorFormat = eacp::GPU::pixelFormatFor(SceneTarget::format);
    descriptor.sampleCount = sampleCount;
    descriptor.depth = true;
    descriptor.depthCompare = eacp::GPU::DepthCompare::Greater;
    descriptor.cullMode = eacp::GPU::CullMode::Back;
    descriptor.frontFace = eacp::GPU::Winding::CounterClockwise;
    solidShader.prepare(descriptor);

    descriptor.blendMode = eacp::GPU::BlendMode::AlphaBlend;
    descriptor.depthWrite = false;
    thinShader.prepare(descriptor);
}

void RodRenderer::add(std::span<const Rod> rods)
{
    auto sorted = eacp::Vector<Rod> {};

    for (const auto& rod: rods)
        if (length(rod.to - rod.from) > 0.f)
            sorted.add(rod);

    if (sorted.empty())
        return;

    std::stable_sort(sorted.begin(), sorted.end(), isDrawnBefore);

    auto instances = eacp::Vector<RodInstance> {};

    for (const auto& rod: sorted)
        instances.add(RodInstance::from(rod));

    auto buffer = eacp::GPU::Device::shared().makeBuffer(instances);

    if (!buffer.isValid())
        return;

    auto group = Group {.bounds = {},
                        .thinnest = std::numeric_limits<float>::max(),
                        .instances = std::move(buffer),
                        .numRods = instances.size(),
                        .castingThicknesses = {}};

    for (const auto& rod: sorted)
    {
        const auto farThickness = rod.farThickness.value_or(rod.thickness);
        const auto thickest = std::max(rod.thickness, farThickness);
        const auto margin = Vec3 {thickest, thickest, thickest};

        for (const auto& end: {rod.from, rod.to})
        {
            group.bounds.include(end - margin);
            group.bounds.include(end + margin);
        }

        group.thinnest = std::min({group.thinnest, rod.thickness, farThickness});
        group.thickest = std::max(group.thickest, thickest);

        if (staysAtEveryDistance(rod))
        {
            ++group.numStaying;

            if (rod.thickness >= thinnestCastingRod)
                group.castingThicknesses.add(rod.thickness);
        }
    }

    numRods += group.numRods;
    groups.add(std::move(group));
}

void RodRenderer::setLight(const Light& light)
{
    solidShader.light.set(light);
    thinShader.light.set(light);
}

void RodRenderer::setShadow(ShadowCaster& shadowCaster)
{
    solidShader.shadow.set(shadowCaster);
    thinShader.shadow.set(shadowCaster);
}

void RodRenderer::drawSolid(eacp::GPU::RenderPass& pass,
                            const Mat4& viewProjection,
                            const Vec3& eye,
                            const Vec2& imageSize)
{
    drawnSolid = drawPart(pass, RodPart::Solid, viewProjection, eye, imageSize);
}

void RodRenderer::drawThin(eacp::GPU::RenderPass& pass,
                           const Mat4& viewProjection,
                           const Vec3& eye,
                           const Vec2& imageSize)
{
    drawnThin = drawPart(pass, RodPart::Thin, viewProjection, eye, imageSize);
}

RodDrawCounts RodRenderer::drawPart(eacp::GPU::RenderPass& pass,
                                    RodPart part,
                                    const Mat4& viewProjection,
                                    const Vec3& eye,
                                    const Vec2& imageSize)
{
    auto counts = RodDrawCounts {};

    if (groups.empty() || !sides.isValid())
        return counts;

    const auto frustum =
        Frustum::fromViewProjection(viewProjection, FrustumPlanes::SidesNearAndFar);
    const auto pixelSize = pixelSizeAtOneMetre(viewProjection, imageSize.y);

    auto hasPart = [&](const Group& group)
    {
        const auto depths = depthRangeOf(group.bounds, viewProjection);

        return part == RodPart::Solid
                   ? group.thickest >= depths.nearest * pixelSize * narrowestRod
                   : group.thinnest < depths.farthest * pixelSize * narrowestRod;
    };

    auto& shader = part == RodPart::Solid ? solidShader : thinShader;
    shader.viewProjection = viewProjection;
    shader.eye = eye;
    shader.pixelSize = pixelSize;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);
    shader.bindTextures(pass);
    pass.setVertexBuffer(*sides.vertices);

    for (const auto& group: groups)
    {
        const auto count = isCloserThan(rodThicknessEaseEnd, group.bounds, eye)
                               ? group.numRods
                               : group.numStaying;

        if (count == 0 || !frustum.containsBox(group.bounds) || !hasPart(group))
            continue;

        drawRods(pass, group, count);
        ++counts.drawCalls;
        counts.rods += count;
        counts.triangles += (std::int64_t) count * trianglesPerRod;
    }

    return counts;
}

void RodRenderer::drawRods(eacp::GPU::RenderPass& pass,
                           const Group& group,
                           int count) const
{
    pass.setVertexBuffer(group.instances, rodInstanceSlot);
    pass.drawIndexedInstanced(
        *sides.indices, sides.indexCount, count, sides.indexFormat);
}

void RodRenderer::prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    caster.prepare(pipeline);
}

void RodRenderer::cast(ShadowCascadePass& cascade)
{
    if (groups.empty() || !sides.isValid())
        return;

    caster.lightViewProjection = cascade.lightViewProjection;
    cascade.pass.setPipeline(caster.pipeline());
    cascade.pass.setUniforms(caster);
    cascade.pass.setVertexBuffer(*sides.vertices);

    for (const auto& group: groups)
    {
        const auto& thicknesses = group.castingThicknesses;
        const auto isSeen = [&](float thickness)
        { return thickness >= cascade.texelSize; };
        const auto count = (int) (std::partition_point(
                                      thicknesses.begin(), thicknesses.end(), isSeen)
                                  - thicknesses.begin());

        if (count == 0 || !cascade.frustum.containsBox(group.bounds))
            continue;

        drawRods(cascade.pass, group, count);
        ++cascade.counts.meshes;
        cascade.counts.triangles += (std::int64_t) count * trianglesPerRod;
    }
}

std::int64_t RodRenderer::gpuBytes() const
{
    auto bytes = sides.isValid() ? sides.vertices->size() + sides.indices->size()
                                 : std::int64_t {};

    for (const auto& group: groups)
        bytes += group.instances.size();

    return bytes;
}
} // namespace blendiny::Render
