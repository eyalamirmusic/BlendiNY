#pragma once

#include "ShadowCaster.h"
#include "StreetObjectShader.h"

#include <array>
#include <optional>
#include <span>

namespace blendiny::Render
{
// Something small that stands on the pavement.
struct StreetObject
{
    StreetObjectShape shape = StreetObjectShape::Hydrant;

    // World metres, on the pavement.
    Vec3 foot;

    // World's: see World/Angles.h.
    float yaw = 0.f;

    // How far the ground rises per metre along the object's own x and z axes. Its
    // uprights stay vertical.
    float slopeAlongX = 0.f;
    float slopeAlongZ = 0.f;

    // sRGB, of the parts that differ between objects of one shape.
    std::uint32_t tint = 0;
};

struct StreetObjectDrawCounts
{
    int drawCalls = 0;

    // Sent to the GPU, which drops those that are too far away.
    int objects = 0;

    std::int64_t triangles = 0;
};

// Draws all small street objects, as instances of one shape for each kind. Main
// thread only.
class StreetObjectRenderer final : public ShadowSource
{
public:
    // The sample count of the SceneTarget to draw into.
    explicit StreetObjectRenderer(int sampleCount);

    // Replaces every object and uploads them once. The objects of a tile are culled
    // together, and drawn in fewer calls when neighbours follow each other.
    void setObjects(std::span<const eacp::Vector<StreetObject>> tiles);

    // Of the next draw(), and of the shadows cast before it.
    void setEye(const Vec3& newEye);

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
    const StreetObjectDrawCounts& lastDrawn() const { return drawn; }

    int objectCount() const { return numObjects; }

    std::int64_t gpuBytes() const;

private:
    // The objects of one shape in one tile, side by side in the buffer.
    struct Group
    {
        Bounds bounds;
        int first = 0;
        int count = 0;
    };

    struct ShapeGroups
    {
        StreetObjectPart part;
        eacp::Vector<Group> groups;
    };

    StreetObjectRenderer(int sampleCount, const StreetObjectShapes& shapes);

    // Call after setPipeline(), from which Direct3D takes the strides.
    bool bindBuffers(eacp::GPU::RenderPass& pass) const;

    void drawShape(eacp::GPU::RenderPass& pass,
                   const ShapeGroups& shape,
                   const EACPModels::Blocks::Frustum& frustum,
                   StreetObjectDrawCounts& counts) const;

    StreetObjectShader shader;
    StreetObjectCasterShader caster;
    eacp::GPU::Buffer shapeVertices;
    eacp::GPU::Buffer shapeIndices;

    // By StreetObjectShape.
    std::array<ShapeGroups, numStreetObjectShapes> shapeGroups;
    std::optional<eacp::GPU::Buffer> objects;
    int numObjects = 0;

    Vec3 eye;
    StreetObjectDrawCounts drawn;
};
} // namespace blendiny::Render
