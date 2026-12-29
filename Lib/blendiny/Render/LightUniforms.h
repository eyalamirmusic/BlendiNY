#pragma once

#include "SkyUniforms.h"

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// Of signals and street objects, for LightUniforms::sunHighlight().
constexpr auto roughnessOfStreetFurniture = 0.66f;

// The light as a member of any ShaderProgram: visit it from reflectMembers(),
// set it before drawing and call the rest from define(). Everything is linear.
struct LightUniforms
{
    void visit(eacp::GPU::ShaderVisitor& visitor);
    void set(const Light& light);

    // `sunVisibility` is 0 in full shadow and 1 in the open.
    eacp::GPU::Float3 sunIrradiance(const eacp::GPU::Float3& unitNormal,
                                    const eacp::GPU::Float& sunVisibility) const;

    eacp::GPU::Float3 skyIrradiance(const eacp::GPU::Float3& unitNormal) const;

    // The radiance a matt surface sends to the eye.
    eacp::GPU::Float3 diffuse(const eacp::GPU::Float3& albedo,
                              const eacp::GPU::Float3& unitNormal,
                              const eacp::GPU::Float& sunVisibility) const;

    // The radiance that a surface which is no metal mirrors from the sun, to add to
    // diffuse(). `roughness` is the square root of the GGX alpha. For the fragment
    // stage, outside any branch, since it takes derivatives of the normal.
    eacp::GPU::Float3 sunHighlight(const eacp::GPU::Float3& unitNormal,
                                   const eacp::GPU::Float3& worldPosition,
                                   const eacp::GPU::Float& roughness,
                                   const eacp::GPU::Float& sunVisibility) const;

    // The same for a metal, which mirrors `facingReflectance` seen straight on. Takes
    // no derivatives: add bendInPixel() to the roughness.
    eacp::GPU::Float3 metalHighlight(const eacp::GPU::Float3& facingReflectance,
                                     const eacp::GPU::Float3& unitNormal,
                                     const eacp::GPU::Float3& worldPosition,
                                     const eacp::GPU::Float& roughness,
                                     const eacp::GPU::Float& sunVisibility) const;

    // diffuse() and sunHighlight() of a surface that is iron by a share of `metalness`,
    // rough enough to mirror the average of the sky. `highlightShare` scales the sun's
    // highlight.
    eacp::GPU::Float3 partlyMetal(const eacp::GPU::Float3& albedo,
                                  const eacp::GPU::Float& metalness,
                                  const eacp::GPU::Float3& unitNormal,
                                  const eacp::GPU::Float3& worldPosition,
                                  const eacp::GPU::Float& roughness,
                                  const eacp::GPU::Float& sunVisibility,
                                  const eacp::GPU::Float& highlightShare) const;

    // How much the normal changes from one pixel to the next. For the fragment stage,
    // outside any branch.
    static eacp::GPU::Float bendInPixel(const eacp::GPU::Float3& unitNormal);

    // What reaches the eye through the fog, faded into the sky behind it by its
    // distance from the eye. The fog goes by `viewDepth`, in metres along the view
    // axis: the w of a perspective clip position. Returns what a SceneTarget holds,
    // from storedInScene(), so it goes to the fragment as it is.
    eacp::GPU::Float3 throughAir(const eacp::GPU::Float3& radiance,
                                 const eacp::GPU::Float3& worldPosition,
                                 const eacp::GPU::Float& viewDepth) const;

    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    eacp::GPU::Uniform<eacp::GPU::Float3> towardsSun;

    // Colour times intensity.
    eacp::GPU::Uniform<eacp::GPU::Float3> sunLight;
    eacp::GPU::Uniform<eacp::GPU::Float3> skyLight;
    eacp::GPU::Uniform<eacp::GPU::Float3> groundLight;

    eacp::GPU::Uniform<eacp::GPU::Float> highlightStrength;

    eacp::GPU::Uniform<eacp::GPU::Float3> fogColour;
    eacp::GPU::Uniform<eacp::GPU::Float> fogDensity;
    eacp::GPU::Uniform<eacp::GPU::Float> horizonFadeStart;
    eacp::GPU::Uniform<eacp::GPU::Float> horizonFadeEnd;

    SkyUniforms sky;

private:
    eacp::GPU::Float3 fogged(const eacp::GPU::Float3& radiance,
                             const eacp::GPU::Float& viewDepth) const;
};
} // namespace blendiny::Render
