#pragma once

#include "MeshShader.h"
#include "ParapetShader.h"
#include "ShadowCaster.h"

#include <optional>

namespace blendiny::Render
{
// What stands on the roofs of one tile.
struct RoofDetails
{
    // Whether other parapets hide both ends, or either end can be seen.
    eacp::Vector<ParapetInstance> joinedParapets;
    eacp::Vector<ParapetInstance> openParapets;

    Mesh waterTanks;
};

// Metres from the eye to the tile. A tank is about a pixel wide there in a 1080
// pixel view.
inline constexpr auto farthestWaterTank = 2500.f;

// Metres. A shadow map with larger texels than these cannot show the shadow of a
// parapet or of a tank.
inline constexpr auto largestParapetShadowTexel = 0.6f;
inline constexpr auto largestTankShadowTexel = 2.f;

// Whether any of the box is closer to the eye than that many metres.
bool isCloserThan(float distance, const Bounds& bounds, const Vec3& eye);

// Draws only the details close enough to be seen, and casts only the shadows that
// the shadow map can show. Main thread only.
class RoofDetailRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit RoofDetailRenderer(int sampleCount);

    // `details` is not needed afterwards.
    void add(const RoofDetails& details);

    // Of the next draw(), and of the shadows cast before it.
    void setEye(const Vec3& newEye) { eye = newEye; }

    // Of the next draw(). Until set, the light at street level.
    void setLight(const Light& light);

    // Of the next draw(), after the caster's own draw() in the same frame. Until
    // set, nothing is in shadow.
    void setShadow(ShadowCaster& caster);

    // The pass must come from SceneTarget::beginPass(), and the projection from
    // Mat4::perspectiveReversedZ.
    void draw(eacp::GPU::RenderPass& pass, const Mat4& viewProjection);

    void prepareToCast(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void cast(ShadowCascadePass& cascade) override;

    // Of the last draw(). The parapets of a tile count as one mesh.
    const DrawCounts& lastDrawn() const { return drawn; }

    std::int64_t gpuBytes() const { return heldBytes; }

private:
    struct ParapetTile
    {
        Bounds bounds;

        // The joined ones first.
        eacp::GPU::Buffer instances;
        int numJoined = 0;
        int numOpen = 0;
    };

    void addParapets(const RoofDetails& details);
    void addWaterTanks(const Mesh& mesh);
    void drawParapets(eacp::GPU::RenderPass& pass,
                      const EACPModels::Blocks::Frustum& frustum,
                      DrawCounts& counts) const;
    void drawWaterTanks(eacp::GPU::RenderPass& pass,
                        const EACPModels::Blocks::Frustum& frustum);

    ParapetShader parapetShader;
    ParapetCasterShader parapetCaster;
    MeshShader tankShader;
    ShadowCasterShader tankCaster {CasterVertices::mesh};

    EACPModels::Blocks::GpuMesh ridge;
    eacp::Vector<ParapetTile> parapets;
    eacp::Vector<EACPModels::Blocks::GpuMesh> tanks;

    Vec3 eye;
    DrawCounts drawn;
    std::int64_t heldBytes = 0;
};
} // namespace blendiny::Render
