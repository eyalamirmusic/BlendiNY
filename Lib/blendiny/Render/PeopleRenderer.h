#pragma once

#include "PersonShader.h"
#include "ShadowCaster.h"

#include <eacp/GPU/Buffer/StreamingBuffers.h>

#include <optional>
#include <span>

namespace blendiny::Render
{
struct PeopleDrawCounts
{
    int drawCalls = 0;
    int people = 0;
    std::int64_t triangles = 0;
};

// Metres. A shadow map with larger texels than this cannot show a person's shadow.
inline constexpr auto largestPersonShadowTexel = 0.23f;

// Draws everyone with the same PersonBody in one call for each pass. Main thread
// only.
class PeopleRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit PeopleRenderer(int sampleCount);

    // Replaces everyone, for the next draw() and the shadows cast before it, and
    // poses those who are close enough to the eye to be seen. The span is not
    // needed afterwards.
    void setPeople(std::span<const Pedestrians::PedestrianAppearance> newPeople,
                   const Vec3& eye);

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

    // Of the last draw(), without the shadows.
    const PeopleDrawCounts& lastDrawn() const { return drawn; }

    // Without the buffers that are written anew in each frame.
    std::int64_t gpuBytes() const;

private:
    struct BodyBuffers
    {
        explicit BodyBuffers(const PersonBody& body);

        int indexCount = 0;
        eacp::GPU::Buffer vertices;
        eacp::GPU::Buffer indices;
    };

    void uploadForThisFrame();

    // False when nobody is in view.
    bool findInView(const EACPModels::Blocks::Frustum& frustum);

    PeopleDrawCounts drawInView(eacp::GPU::RenderPass& pass);

    PersonShader shader;
    PersonCasterShader caster;

    // Both by PersonBodyKind::index().
    eacp::OwnedVector<BodyBuffers> bodies;
    eacp::Array<eacp::Vector<PersonInstance>, numPersonBodies> inView;

    PackedPeople people;

    // The device's number of the frame that has the bones and colours.
    std::optional<std::uint64_t> uploadedFrame;
    eacp::GPU::StreamingBuffers storage {eacp::GPU::BufferUsage::Storage};
    eacp::GPU::StreamingBuffers instances {eacp::GPU::BufferUsage::Vertex};
    eacp::GPU::BufferRange bones;
    eacp::GPU::BufferRange colours;

    PeopleDrawCounts drawn;
};
} // namespace blendiny::Render
