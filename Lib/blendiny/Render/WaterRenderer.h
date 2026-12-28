#pragma once

#include "MeshRenderer.h"
#include "WaterShader.h"

namespace blendiny::Render
{
using EACPModels::Blocks::WindWaves;

// Lengths in metres; the directions are the ones the waves travel in.
struct WaterWaves
{
    WindWaves swell {
        .strength = 0.07f, .longestWave = 9.f, .direction = {0.573f, -0.82f}};
    WindWaves chop {
        .strength = 0.085f, .longestWave = 5.3f, .direction = {0.961f, -0.276f}};
};

constexpr auto wavesOfPonds = WaterWaves {.swell = {.strength = 0.016f,
                                                    .longestWave = 4.4f,
                                                    .direction = {0.573f, -0.82f}},
                                          .chop = {.strength = 0.014f,
                                                   .longestWave = 1.7f,
                                                   .direction = {0.961f, -0.276f}}};

// Flat stretches of open water and ponds. Main thread only.
class WaterRenderer
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit WaterRenderer(int sampleCount);

    // Level triangles that face up; only their positions are used. `mesh` is not
    // needed afterwards. An empty one is ignored.
    void add(const Mesh& mesh);

    // The same for calm inland water. The red of the vertices is how brown it is,
    // from 0 to 1.
    void addPond(const Mesh& mesh);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass,
              const Mat4& viewProjection,
              const Vec3& eye);

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    // Of the next draw(). The waves are a function of this alone, so equal times
    // give equal pictures. Keep it below a day: precision runs out after that.
    void setTime(float seconds);

    // Of the next draw(), but not on ponds.
    void setWaves(const WaterWaves& newWaves);

    // Of the last draw().
    const DrawCounts& lastDrawn() const { return drawn; }

    int meshCount() const { return rivers.meshes.size() + ponds.meshes.size(); }
    std::int64_t gpuBytes() const { return heldBytes; }

private:
    struct Waters
    {
        WaterShader shader;
        WaterWaves waves;
        eacp::Vector<EACPModels::Blocks::GpuMesh> meshes;
    };

    void add(Waters& waters, const Mesh& mesh);
    void draw(Waters& waters,
              eacp::GPU::RenderPass& pass,
              const Mat4& viewProjection,
              const Vec3& eye);

    Waters rivers {WaterShader {WaterKind::River}, {}, {}};
    Waters ponds {WaterShader {WaterKind::Pond}, wavesOfPonds, {}};
    float time = 0.f;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
