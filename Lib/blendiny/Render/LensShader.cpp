#include "LensShader.h"

#include "LightMeter.h"
#include "SceneRadiance.h"
#include "ScreenDither.h"
#include "ToneShader.h"

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float vignetteAt(const Float2& pixel, const Float2& imageSize)
{
    auto fromMiddle = pixel / imageSize - 0.5f;
    return 1.f - 0.336f * dot(fromMiddle, fromMiddle);
}

// Hides the steps between the shades of a display.
Float grainAt(const Float2& pixel)
{
    return 0.012f * (ditherAt(pixel) - 0.5f);
}
} // namespace

LensShader::LensShader()
{
    compile();
}

void LensShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, scene)
    surface.visit(visitor);
    contact.visit(visitor);
    sky.visit(visitor);
    response.visit(visitor);
}

void LensShader::define()
{
    auto corner = vertexInput(&EACPModels::Blocks::FullscreenCornerVertex::position);
    setPosition(float4(corner, 0.f, 1.f));

    auto pixel = fragmentCoordinate().xy();
    auto nearby = lightNear(scene, pixel, surface.imageSize);
    auto position = surface.positionAt(pixel);
    auto facing = surface.facingAt(pixel, position);
    auto stored = load(scene, toInt(pixel), 0);
    auto drawn = radianceFromScene(stored.xyz());
    auto shinesByItself = stored.w() < 0.5f;

    // Effects on the light of a surface change `radiance` here, before the response.
    auto radiance = contact.fallOn(*this, drawn, surface, pixel, position, facing);
    radiance = sky.exposed(*this, radiance, position, facing);
    radiance = select(shinesByItself, drawn, radiance);

    auto graded = response.respondTo(radiance, nearby, position, facing);
    auto shown = toneMapped(*this, graded * vignetteAt(pixel, surface.imageSize));

    setFragment(float4(shown + grainAt(pixel), 1.f));
}
} // namespace blendiny::Render
