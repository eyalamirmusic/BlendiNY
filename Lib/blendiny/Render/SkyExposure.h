#pragma once

#include "BouncedLight.h"
#include "FadingBakedLight.h"
#include "Light.h"
#include "SceneSurface.h"

#include <EACPModels/Scene/SceneCamera.h>
#include <EACPModelsBlocks/Program/ComposedProgram.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
struct WorldSurface
{
    eacp::GPU::Float3 position;

    // Of unit length.
    eacp::GPU::Float3 normal;
};

// How the city stands around a surface.
struct Enclosure
{
    // The share of the sky it hides from a surface that faces up, and from one that
    // faces sideways.
    eacp::GPU::Float hiddenSky;
    eacp::GPU::Float hiddenSkyline;

    // Above 0 where the city is more open towards the sun than away from it, and
    // below 0 where it is less.
    eacp::GPU::Float openingToSun;

    // 1 with walls close on every side, as in a room.
    eacp::GPU::Float indoors;
};

// Light that has reached the eye from a surface.
struct SeenLight
{
    eacp::GPU::Float3 radiance;

    // In metres along the view axis.
    eacp::GPU::Float depth;

    // The y of the surface's normal, in the world.
    eacp::GPU::Float normalHeight;

    // As in SurfaceFacing.
    eacp::GPU::Float flatness;
};

// Darkens and tints what the buildings around it hide from the sky, and adds the
// light that sunlit walls reflect. A member of any ShaderProgram: visit it from
// reflectMembers(), set it before drawing and call the rest from define().
struct SkyExposure
{
    static constexpr auto farthestDepth = 500.f;

    SkyExposure();

    void visit(eacp::GPU::ShaderVisitor& visitor);
    void set(const ShownBakedLight& bakedLight,
             const EACPModels::SceneCamera& camera,
             const Light& light);

    // From linear radiance to linear radiance. `position` and `facing` are those of
    // the pixel in a SceneSurface.
    eacp::GPU::Float3 exposed(EACPModels::Blocks::ComposedProgram& program,
                              const eacp::GPU::Float3& radiance,
                              const eacp::GPU::Float3& position,
                              const SurfaceFacing& facing) const;

    WorldSurface inWorld(const eacp::GPU::Float3& position,
                         const eacp::GPU::Float3& normal) const;

    Enclosure enclosureOf(const WorldSurface& surface) const;

    // `bounced` is what BouncedLight finds arriving at the surface.
    eacp::GPU::Float3 lightWithin(const Enclosure& enclosure,
                                  const SeenLight& seen,
                                  const eacp::GPU::Float3& bounced) const;

    // What stands in for maps that are not loaded.
    BakedMapTexture openGround;

    BouncedLight bouncedLight;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> roofHeights;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> roofSampler;
    eacp::GPU::Uniform<eacp::GPU::Float2> mapOrigin;
    eacp::GPU::Uniform<eacp::GPU::Float2> mapExtent;

    // How much of the effect is seen.
    eacp::GPU::Uniform<eacp::GPU::Float> share;

    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    // The world's axes in view space.
    eacp::GPU::Uniform<eacp::GPU::Float3> eastwards;
    eacp::GPU::Uniform<eacp::GPU::Float3> upwards;
    eacp::GPU::Uniform<eacp::GPU::Float3> southwards;

    // As in Light.
    eacp::GPU::Uniform<eacp::GPU::Float> aloft;

private:
    struct Outlook;

    Outlook outlookTo(const eacp::Maths::Vec2& side,
                      const WorldSurface& surface) const;

    eacp::GPU::Float3 toWorldAxes(const eacp::GPU::Float3& inView) const;

    eacp::GPU::Float3 amongWalls(const eacp::GPU::Float3& radiance,
                                 const Enclosure& enclosure,
                                 const SeenLight& seen) const;
};
} // namespace blendiny::Render
