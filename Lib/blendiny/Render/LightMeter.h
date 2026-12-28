#pragma once

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// What surrounds a pixel in a SceneTarget, up to 29 pixels away.
struct NearbyLight
{
    // From 0 in the dark up to 1. Each place counts as Y / (Y + 0.205) with its
    // luminance Y, so that one bright sign does not outweigh the rest.
    eacp::GPU::Float brightness;

    // The sum over 24 places of the radiance above 0.68.
    eacp::GPU::Float3 glow;
};

// For a define(), once per scene. `pixel` is as from fragmentCoordinate(). Makes
// sample() filter the scene linearly.
NearbyLight lightNear(eacp::GPU::Uniform<eacp::GPU::Texture2D>& scene,
                      const eacp::GPU::Float2& pixel,
                      const eacp::GPU::Float2& imageSize);
} // namespace blendiny::Render
