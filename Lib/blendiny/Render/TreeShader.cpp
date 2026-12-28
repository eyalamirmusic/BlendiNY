#include "TreeShader.h"

#include "ScreenDither.h"
#include "VertexDecoding.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto closeChangeSpread =
    farthestCloseTreeChange - nearestCloseTreeChange - closeTreeChangeLength;

static_assert(nearestCloseTreeChange + closeTreeChangeLength <= nearestTreeChange);
static_assert(farthestCloseTreeChange <= farthestTreeChange - treeChangeLength);

Float3 turnedByYaw(const Float3& vector, const Float& yaw)
{
    auto cosine = cos(yaw);
    auto sine = sin(yaw);

    return float3(cosine * vector.x() + sine * vector.z(),
                  vector.y(),
                  cosine * vector.z() - sine * vector.x());
}

// A tree's yaw is random, so it also serves to spread the changes out.
Float turnShareOf(const Float& yaw)
{
    return fract(yaw * (1.f / eacp::Maths::twoPi));
}

Float changeStartOf(const Float& yaw)
{
    constexpr auto spread =
        farthestTreeChange - nearestTreeChange - treeChangeLength;
    return nearestTreeChange + turnShareOf(yaw) * spread;
}

Float closeChangeStartOf(const Float& yaw)
{
    return nearestCloseTreeChange + turnShareOf(yaw) * closeChangeSpread;
}

// Dark lines up the trunk that fade before they are too fine to show.
Float furrowTone(const Float& around, const Float& height, const Float& viewDepth)
{
    constexpr auto farthestFurrow = 26.f;
    constexpr auto depth = 0.42f;

    auto turn = around * eacp::Maths::twoPi;
    auto bends = 0.9f * sin(height * 3.1f) + 0.5f * sin(height * 7.3f + 1.f);
    auto wide = sin(turn * 7.f + bends);
    auto fine = sin(turn * 17.f - 1.7f * bends + 2.f * sin(height * 4.7f));
    auto cracks = 0.6f * wide * wide + 0.4f * fine * fine;

    return 1.f
           + depth * clamp(1.f - viewDepth / farthestFurrow, 0.f, 1.f)
                 * (0.75f - 1.5f * cracks * cracks);
}
} // namespace

float closeTreeChangeStart(const TreeInstance& tree)
{
    auto turns = tree.yaw * (1.f / eacp::Maths::twoPi);
    return nearestCloseTreeChange + (turns - std::floor(turns)) * closeChangeSpread;
}

bool castsCloseShadow(const TreeInstance& tree, const Vec3& eye)
{
    return eacp::Maths::length(tree.position - eye)
           < closeTreeChangeStart(tree) + 0.5f * closeTreeChangeLength;
}

TreeShader::TreeShader(TreeLeaves leavesToDraw, int samplesPerPixel)
    : leaves(leavesToDraw)
    , sampleCount(samplesPerPixel)
{
    leafImage.sampling.filter = TextureFilter::Linear;
    compile();
}

void TreeShader::setDetail(TreeDetail detail)
{
    drawsNearTrees = detail == TreeDetail::Near ? 1.f : 0.f;
}

void TreeShader::setForm(const CrownShape& shape, bool hasCloseTemplate)
{
    crown = Vec3 {shape.radius, shape.middle, shape.halfHeight};
    changesUpClose = hasCloseTemplate ? 1.f : 0.f;
}

void TreeShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(
        visitor, viewProjection, eye, drawsNearTrees, changesUpClose, crown)

    if (leaves == TreeLeaves::Cards)
        EACP_GPU_FIELDS(visitor, leafImage)

    light.visit(visitor);
    shadow.visit(visitor);
}

Float TreeShader::sunPathInCrown(const Float3& templatePoint,
                                 const Float3& scale,
                                 const Float& yaw) const
{
    auto extent = float3(crown.x(), crown.z(), crown.x());
    auto place =
        float3(templatePoint.x(), templatePoint.y() - crown.y(), templatePoint.z())
        / extent;
    auto step = turnedByYaw(light.towardsSun, 0.f - yaw) / (scale * extent);

    auto stepSquared = dot(step, step);
    auto along = dot(place, step);
    auto outside = dot(place, place) - 1.f;
    auto root = sqrt(max(along * along - stepSquared * outside, 0.f));

    return max((root - along) / stepSquared, 0.f);
}

Float TreeShader::cutToCoverage(const Float& coverage)
{
    constexpr auto smallestSlope = 1e-3f;

    auto sharpened = clamp(
        (coverage - 0.5f) / max(fwidth(coverage), smallestSlope) + 0.5f, 0.f, 1.f);

    if (sampleCount == 1)
        return sharpened - 0.5f;

    auto mask = select(sharpened > 0.5f / (float) sampleCount, 1u, 0u);

    for (auto sample = 1; sample < sampleCount; ++sample)
    {
        auto needed = ((float) sample + 0.5f) / (float) sampleCount;
        mask = mask | select(sharpened > needed, 1u << sample, 0u);
    }

    setSampleMask(mask);
    return sharpened - 0.5f / (float) sampleCount;
}

void TreeShader::define()
{
    constexpr auto throughLeaves = 0.36f;
    auto tintThroughLeaves = float3(constant(1.12f), 1.2f, 0.55f);
    const auto showsCards = leaves == TreeLeaves::Cards;

    auto templatePoint = vertexInput(&TreeVertex::position);
    auto templateNormal = vertexInput(&TreeVertex::normal);
    auto shadeAndLeaf = vertexInput(&TreeVertex::shadeAndLeaf);

    auto foot = instanceInput(&TreeInstance::position, treeInstanceSlot);
    auto yaw = instanceInput(&TreeInstance::yaw, treeInstanceSlot);
    auto scale = instanceInput(&TreeInstance::scale, treeInstanceSlot);
    auto leafAndForm = instanceInput(&TreeInstance::leafAndForm, treeInstanceSlot);
    auto bark = instanceInput(&TreeInstance::bark, treeInstanceSlot);

    auto distance = length(foot - eye);
    auto changedFromClose = clamp(
        (distance - closeChangeStartOf(yaw)) / closeTreeChangeLength, 0.f, 1.f);
    auto changedToFar =
        clamp((distance - changeStartOf(yaw)) / treeChangeLength, 0.f, 1.f);

    // Of the pixels that the closer and the farther change leave to this detail.
    auto shareLeftByClose =
        showsCards ? 1.f - changedFromClose
                   : mix(constant(1.f), changedFromClose, changesUpClose);
    auto shareLeftByFar =
        showsCards ? constant(1.f)
                   : mix(changedToFar, 1.f - changedToFar, drawsNearTrees);

    auto sizeHere = select(
        min(shareLeftByClose, shareLeftByFar) > 0.f, constant(1.f), constant(0.f));
    auto offset = turnedByYaw(templatePoint * scale * sizeHere, yaw);
    auto position = foot + offset;
    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(clipPosition);

    auto normal =
        normalize(turnedByYaw(normalFromOctahedral(templateNormal) / scale, yaw));
    auto colour = mix(bark.xyz(), leafAndForm.xyz(), shadeAndLeaf.y());

    auto surfaceNormal = normalize(varying(normal));
    auto albedo = varying(colour * shadeAndLeaf.x(), insideTriangle);
    auto viewDepth = varying(clipPosition.w());
    auto isLeaf = varying(shadeAndLeaf.y());

    // A leaf turned from the sun is lit through the crown, which must not count as
    // its shadow.
    auto turnedAway = 1.f - smoothstep(-0.25f, 0.05f, dot(normal, light.towardsSun));
    auto shadowGap = shadeAndLeaf.y()
                     * (scale.x() * leafShadowGap
                        + turnedAway * sunPathInCrown(templatePoint, scale, yaw));
    auto shadedPlace = varying(position + light.towardsSun * shadowGap);
    auto sunVisibility =
        shadow.sunVisibility(*this, shadedPlace, surfaceNormal, light.towardsSun);

    auto litFromBehind = light.sunIrradiance(surfaceNormal * -1.f, sunVisibility)
                         + light.skyLight * (0.5f - 0.5f * surfaceNormal.y());
    auto seenThrough = varying(leafAndForm.xyz() * shadeAndLeaf.y()
                                   * mix(shadeAndLeaf.x(), constant(1.f), 0.4f),
                               insideTriangle);

    auto radiance = light.diffuse(albedo, surfaceNormal, sunVisibility)
                    + seenThrough * tintThroughLeaves * litFromBehind
                          * (throughLeaves / std::numbers::pi_v<float>);

    // Two templates take turns, so that each pixel shows one of them.
    auto dither = ditherAt(fragmentCoordinate().xy());
    auto leftByClose = varying(shareLeftByClose, Interpolation::flat());
    auto leftByFar = varying(shareLeftByFar, Interpolation::flat());

    if (showsCards)
    {
        auto place = varying(shadeAndLeaf.zw());
        auto height = varying(templatePoint.y());
        auto texel = sample(leafImage, place);
        auto coverage = mix(constant(1.f), texel.x(), isLeaf);
        auto furrows =
            mix(constant(1.f), furrowTone(place.x(), height, viewDepth), place.y());
        auto leafTone = texel.y() * (255.f / 128.f);

        radiance = radiance * mix(furrows, leafTone, isLeaf);
        setDiscardBelow(min(cutToCoverage(coverage), leftByClose - dither), 0.f);
    }
    else
    {
        auto turn = mix(1.f - dither, dither, drawsNearTrees);
        setDiscardBelow(min(leftByFar - turn, leftByClose - (1.f - dither)), 0.f);
    }

    setFragment(
        float4(light.throughAir(radiance, varying(position), viewDepth), 1.f));
}

TreeCasterShader::TreeCasterShader(TreeLeaves leavesToCast)
    : leaves(leavesToCast)
{
    leafImage.sampling.filter = TextureFilter::Linear;
    compile();
}

void TreeCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection)

    if (leaves == TreeLeaves::Cards)
        EACP_GPU_FIELDS(visitor, leafImage)
    else
        EACP_GPU_FIELDS(visitor, eye, leavesOutClose)
}

void TreeCasterShader::define()
{
    auto templatePoint = vertexInput(&TreeVertex::position);
    auto foot = instanceInput(&TreeInstance::position, treeInstanceSlot);
    auto yaw = instanceInput(&TreeInstance::yaw, treeInstanceSlot);
    auto scale = instanceInput(&TreeInstance::scale, treeInstanceSlot);

    auto placed = [&](const Float3& point)
    {
        auto position = foot + turnedByYaw(point * scale, yaw);
        return lightViewProjection * float4(position, 1.f);
    };

    if (leaves == TreeLeaves::Cards)
    {
        auto shadeAndLeaf = vertexInput(&TreeVertex::shadeAndLeaf);
        setPosition(placed(templatePoint));

        auto coverage = sample(leafImage, varying(shadeAndLeaf.zw())).x();
        setDiscardBelow(mix(constant(1.f), coverage, varying(shadeAndLeaf.y())),
                        0.5f);
    }
    else
    {
        auto closeEnd = closeChangeStartOf(yaw) + 0.5f * closeTreeChangeLength;
        auto isClose =
            select(length(foot - eye) < closeEnd, constant(1.f), constant(0.f));
        setPosition(placed(templatePoint * (1.f - isClose * leavesOutClose)));
    }

    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
