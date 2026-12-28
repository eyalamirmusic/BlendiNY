#pragma once

#include <EACPModels/Scene/SceneCamera.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
struct SurfaceFacing
{
    // Of unit length in view space, towards the eye.
    eacp::GPU::Float3 normal;

    // 1 where the depth changes little from pixel to pixel, 0 at an edge or where
    // the surface is seen almost edge-on.
    eacp::GPU::Float flatness;
};

// The surfaces in a SceneTarget, worked out from its reversed depth. A member of
// any ShaderProgram: visit it from reflectMembers(), set it before drawing and call
// the rest from define(). View space is in metres: x to the right, y up and the
// camera looking along -z.
struct SceneSurface
{
    // Metres along the view axis. Nothing lies beyond it, and the sky lies at it.
    static constexpr auto farthestDistance = 6800.f;

    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The scene needs a sampleable depth and must outlive the frame. The projection
    // it was drawn with must have no far plane.
    void set(const eacp::GPU::Texture& scene, const EACPModels::SceneCamera& camera);

    // In view space. `pixel` is as from fragmentCoordinate(); outside the image
    // everything lies at the farthest distance.
    eacp::GPU::Float3 positionAt(const eacp::GPU::Float2& pixel) const;

    // Of a point this far along the view axis, also outside the image.
    eacp::GPU::Float3 positionAt(const eacp::GPU::Float2& pixel,
                                 const eacp::GPU::Float& distance) const;

    // The height in metres that a pixel covers there.
    eacp::GPU::Float pixelSizeAt(const eacp::GPU::Float3& position) const;

    // `position` is that of the same pixel.
    SurfaceFacing facingAt(const eacp::GPU::Float2& pixel,
                           const eacp::GPU::Float3& position) const;

    eacp::GPU::Uniform<eacp::GPU::TextureDepth2D> depth;
    eacp::GPU::Uniform<eacp::GPU::Float2> imageSize;

    // Half the width and height of the view at one metre.
    eacp::GPU::Uniform<eacp::GPU::Float2> viewExtent;

    eacp::GPU::Uniform<eacp::GPU::Float> nearDistance;

    // Where in its pixel the depth was taken, from the top left.
    eacp::GPU::Uniform<eacp::GPU::Float2> depthSample;
};
} // namespace blendiny::Render
