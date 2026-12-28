#pragma once

#include "MeshRenderer.h"
#include "WallMesh.h"

#include <EACPModelsBlocks/Shadows/CascadedShadowMap.h>

namespace blendiny::Render
{
// Tuned for streets under Manhattan's tallest towers, and in flight for the city
// below. The altitude is in metres above sea level, and only matters in steps.
EACPModels::Blocks::CascadedShadowMapSettings
    cityShadowSettings(float eyeAltitude = 0.f);

enum class CasterVertices : std::uint8_t
{
    mesh,
    wall
};

struct ShadowCasterShader final : eacp::GPU::ShaderProgram
{
    explicit ShadowCasterShader(CasterVertices verticesToRead);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;

private:
    CasterVertices vertices;
};

// One cascade while its casters are drawn.
struct ShadowCascadePass
{
    void draw(ShadowCasterShader& shader,
              std::span<const EACPModels::Blocks::GpuMesh> meshes);

    // From 0, the nearest.
    int cascade = 0;

    eacp::GPU::RenderPass pass;
    Mat4 lightViewProjection;

    // Its sides only: what stands between the sun and the cascade casts too.
    EACPModels::Blocks::Frustum frustum;

    // Metres.
    float texelSize = 0.f;

    // Whoever draws into the pass adds to these.
    DrawCounts counts;
};

// Casters that need a shader of their own, such as instanced ones.
class ShadowSource
{
public:
    virtual ~ShadowSource() = default;

    // Prepares a program that writes depth only. Called before the first cast()
    // and again whenever the pipeline changes.
    virtual void
        prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) = 0;

    // Called for each cascade in every frame.
    virtual void cast(ShadowCascadePass& cascade) = 0;
};

struct ShadowCasters
{
    // Of MeshVertex: MeshRenderer::shadowCasters().
    std::span<const EACPModels::Blocks::GpuMesh> meshes;

    // Of WallVertex: WallRenderer::uploadedMeshes().
    std::span<const EACPModels::Blocks::GpuMesh> walls;
};

// Draws the sun's view of the city into a cascaded shadow map. Main thread only.
class ShadowCaster
{
public:
    using Settings = EACPModels::Blocks::CascadedShadowMapSettings;

    explicit ShadowCaster(const Settings& settings = cityShadowSettings());

    void setSettings(const Settings& settings) { map.setSettings(settings); }

    // Casts in every later draw(), so it must outlive the last of them.
    void addSource(ShadowSource& source);

    // Opens a pass for each cascade, so call it with no pass open, before the
    // pass that receives the shadows. The camera's near and far planes are ignored.
    void draw(eacp::GPU::Frame& frame,
              const ShadowCasters& casters,
              const EACPModels::SceneCamera& camera,
              float aspectRatio,
              const Vec3& towardsSun);

    // After draw(). A receiving shader takes it through ShadowUniforms::set().
    EACPModels::Blocks::CascadedShadowMap& shadowMap() { return map; }

    // Of the last draw(); zero while the shadow filter is off.
    int cascadeCount() const;

    // Of the last draw(), nearest cascade first.
    const DrawCounts& lastDrawn(int cascade) const { return drawn[cascade]; }

    // Of the shadow maps alone, once drawn.
    std::int64_t gpuBytes() const;

private:
    void preparePipelines();
    void drawCascade(eacp::GPU::Frame& frame,
                     int cascade,
                     const ShadowCasters& casters);

    static constexpr auto neverPrepared = -1;

    EACPModels::Blocks::CascadedShadowMap map;
    ShadowCasterShader meshShader {CasterVertices::mesh};
    ShadowCasterShader wallShader {CasterVertices::wall};
    eacp::Vector<ShadowSource*> sources;
    int preparedGeneration = neverPrepared;
    eacp::Array<DrawCounts, EACPModels::Blocks::maxCascades> drawn {};
};
} // namespace blendiny::Render
