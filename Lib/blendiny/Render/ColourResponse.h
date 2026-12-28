#pragma once

#include "Light.h"
#include "LightMeter.h"
#include "SceneSurface.h"

#include <EACPModels/Scene/SceneCamera.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// How the original's camera responds to the light of an afternoon. A member of any
// ShaderProgram: visit it from reflectMembers(), set it before drawing and call the
// rest from define().
struct ColourResponse
{
    void visit(eacp::GPU::ShaderVisitor& visitor);
    void set(const Light& light, const EACPModels::SceneCamera& camera);

    // From linear radiance to linear radiance, before the tone curve. `position` and
    // `facing` are those of the pixel in a SceneSurface.
    eacp::GPU::Float3 respondTo(const eacp::GPU::Float3& radiance,
                                const NearbyLight& nearby,
                                const eacp::GPU::Float3& position,
                                const SurfaceFacing& facing) const;

    // In view space.
    eacp::GPU::Uniform<eacp::GPU::Float3> upwards;
    eacp::GPU::Uniform<eacp::GPU::Float3> towardsSun;

    // Of the air between the eye and what it sees, away from the sun and towards it.
    eacp::GPU::Uniform<eacp::GPU::Float3> airColour;
    eacp::GPU::Uniform<eacp::GPU::Float3> airColourInGlare;

    // As in Light.
    eacp::GPU::Uniform<eacp::GPU::Float> aloft;

private:
    struct View;

    View viewOf(const eacp::GPU::Float3& position,
                const SurfaceFacing& facing) const;

    eacp::GPU::Float3 adaptedToOpenSky(const eacp::GPU::Float3& radiance,
                                       const View& view) const;
    eacp::GPU::Float3 throughOpenAir(const eacp::GPU::Float3& radiance,
                                     const View& view) const;
    eacp::GPU::Float3 throughStreetAir(const eacp::GPU::Float3& radiance,
                                       const View& view) const;
    eacp::GPU::Float3 onFilm(const eacp::GPU::Float3& radiance,
                             const NearbyLight& nearby,
                             const eacp::GPU::Float& ownBrightness,
                             const View& view) const;
};
} // namespace blendiny::Render
