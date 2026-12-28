#include "ShadowCaster.h"

#include <EACPModelsBlocks/Shadows/ShadowReceiver.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace blendiny::Render
{
using namespace EACPModels::Blocks;

namespace
{
// The view's own near plane would spend whole cascades on the first metre.
constexpr auto fittedNearPlane = 1.f;

constexpr auto aboveEveryStreet = 100.f;

EACPModels::SceneCamera cameraToFit(const EACPModels::SceneCamera& camera)
{
    auto fitted = camera;
    fitted.nearPlane = fittedNearPlane;
    fitted.farPlane = std::numeric_limits<float>::infinity();

    return fitted;
}

// Every change of the cascades' sizes moves every shadow edge by a little.
float steppedAltitude(float altitude)
{
    constexpr auto stepsPerDoubling = 2.f;
    const auto doublings = std::log2(altitude / aboveEveryStreet);

    return aboveEveryStreet
           * std::exp2(std::floor(doublings * stepsPerDoubling) / stepsPerDoubling);
}

float blendForFirstSplit(float distance, const CascadedShadowMapSettings& settings)
{
    const auto cascades = (float) settings.numCascades;
    const auto evenly = settings.shadowDistance / cascades;
    const auto logarithmically =
        fittedNearPlane
        * std::pow(settings.shadowDistance / fittedNearPlane, 1.f / cascades);

    return std::clamp(
        (evenly - distance) / (evenly - logarithmically), 0.f, settings.splitBlend);
}

void fitToFlight(CascadedShadowMapSettings& settings, float altitude)
{
    constexpr auto farthestShadow = 5000.f;
    constexpr auto reachPerMetreClimbed = 4.f;

    const auto stepped = steppedAltitude(altitude);
    const auto groundBelow = stepped * std::numbers::sqrt2_v<float>;
    settings.shadowDistance =
        std::min(settings.shadowDistance
                     + reachPerMetreClimbed * (stepped - aboveEveryStreet),
                 farthestShadow);
    settings.splitBlend = blendForFirstSplit(groundBelow, settings);
}
} // namespace

CascadedShadowMapSettings cityShadowSettings(float eyeAltitude)
{
    constexpr auto texelsBetweenTaps = 1.f;
    constexpr auto metresTowardsSunToTallestRoof = 700.f;

    auto settings = CascadedShadowMapSettings {};
    settings.size = 2048;
    settings.numCascades = 4;
    settings.filter = ShadowFilter::Taps9;
    settings.filterRadiusTexels = texelsBetweenTaps / nineTapSpacing;
    settings.normalOffsetTexels = 1.f;
    settings.casterReach = metresTowardsSunToTallestRoof;
    settings.shadowDistance = 1500.f;
    settings.splitBlend = 0.9f;

    if (eyeAltitude > aboveEveryStreet)
        fitToFlight(settings, eyeAltitude);

    return settings;
}

ShadowCasterShader::ShadowCasterShader(CasterVertices verticesToRead)
    : vertices(verticesToRead)
{
    compile();
}

void ShadowCasterShader::reflectMembers(eacp::GPU::ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection)
}

void ShadowCasterShader::define()
{
    using eacp::GPU::float4;

    auto position = vertices == CasterVertices::wall
                        ? vertexInput(&WallVertex::position)
                        : vertexInput(&MeshVertex::position);

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}

void ShadowCascadePass::draw(ShadowCasterShader& shader,
                             std::span<const GpuMesh> meshes)
{
    shader.lightViewProjection = lightViewProjection;
    pass.setPipeline(shader.pipeline());
    pass.setUniforms(shader);

    for (const auto& mesh: meshes)
    {
        if (!frustum.containsBox(mesh.bounds))
            continue;

        pass.setVertexBuffer(*mesh.vertices);
        pass.drawIndexed(*mesh.indices, mesh.indexCount, mesh.indexFormat);

        ++counts.meshes;
        counts.triangles += mesh.indexCount / 3;
    }
}

ShadowCaster::ShadowCaster(const Settings& settings)
    : map(settings)
{
}

void ShadowCaster::addSource(ShadowSource& source)
{
    sources.add(&source);
    preparedGeneration = neverPrepared;
}

int ShadowCaster::cascadeCount() const
{
    return map.isEnabled() ? map.getNumCascades() : 0;
}

void ShadowCaster::draw(eacp::GPU::Frame& frame,
                        const ShadowCasters& casters,
                        const EACPModels::SceneCamera& camera,
                        float aspectRatio,
                        const Vec3& towardsSun)
{
    drawn.fill({});
    map.fitAround(cameraToFit(camera), aspectRatio, towardsSun);

    if (!map.isEnabled())
        return;

    preparePipelines();

    for (auto cascade = 0; cascade < cascadeCount(); ++cascade)
        drawCascade(frame, cascade, casters);
}

void ShadowCaster::preparePipelines()
{
    if (preparedGeneration == map.getGeneration())
        return;

    const auto pipeline = map.makeCasterPipeline();
    meshShader.prepare(pipeline);
    wallShader.prepare(pipeline);

    for (auto* source: sources)
        source->prepareToCast(pipeline);

    preparedGeneration = map.getGeneration();
}

void ShadowCaster::drawCascade(eacp::GPU::Frame& frame,
                               int cascade,
                               const ShadowCasters& casters)
{
    auto pass = ShadowCascadePass {
        .cascade = cascade,
        .pass = map.beginCasterPass(frame, cascade),
        .lightViewProjection = map.getCascade(cascade).viewProjection,
        .frustum = map.getCasterFrustum(cascade),
        .texelSize = map.getCascade(cascade).texelWorldSize,
        .counts = {}};

    pass.draw(meshShader, casters.meshes);
    pass.draw(wallShader, casters.walls);

    for (auto* source: sources)
        source->cast(pass);

    drawn[cascade] = pass.counts;
}

std::int64_t ShadowCaster::gpuBytes() const
{
    constexpr auto depthTexelBytes = 4;

    const auto size = (std::int64_t) map.getSettings().size;
    const auto colourTexelBytes =
        eacp::GPU::bytesPerPixel(getShadowTargetColourFormat());

    return size * size * cascadeCount() * (depthTexelBytes + colourTexelBytes);
}
} // namespace blendiny::Render
