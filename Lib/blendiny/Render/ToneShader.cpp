#include "ToneShader.h"

#include "SceneRadiance.h"

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>
#include <EACPModelsBlocks/Shading/ToneCurve.h>

namespace blendiny::Render
{
using namespace eacp::GPU;
using namespace EACPModels::Blocks;

Float3 toneMapped(ComposedProgram& program, const Float3& radiance)
{
    auto curve = declareToneCurve(program, ToneCurve::Aces);

    return applyToneCurve(curve, radiance * sceneExposure);
}

ToneShader::ToneShader()
{
    compile();
}

void ToneShader::define()
{
    auto corner = vertexInput(&FullscreenCornerVertex::position);
    setPosition(float4(corner, 0.f, 1.f));

    auto stored = load(scene, toInt(fragmentCoordinate().xy()), 0).xyz();

    setFragment(float4(toneMapped(*this, radianceFromScene(stored)), 1.f));
}
} // namespace blendiny::Render
