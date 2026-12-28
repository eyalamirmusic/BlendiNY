#include "ShadowUniforms.h"

#include "ShadowCaster.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using namespace EACPModels::Blocks;

ShadowUniforms::ShadowUniforms()
    : emptyMap(
          makeShadowTarget({.size = 1, .kind = TextureType::TwoDArray, .layers = 1}))
{
    setUnshadowed();
}

void ShadowUniforms::visit(ShaderVisitor& visitor)
{
    cascades.visit(visitor);
}

void ShadowUniforms::set(ShadowCaster& caster)
{
    if (caster.cascadeCount() > 0)
        cascades.set(caster.shadowMap());
    else
        setUnshadowed();
}

void ShadowUniforms::setUnshadowed()
{
    cascades.setUnshadowed(emptyMap);
}

Float ShadowUniforms::sunVisibility(ComposedProgram& program,
                                    const Float3& world,
                                    const Float3& unitNormal,
                                    const Float3& towardsSun) const
{
    auto filter = declareShadowFilter(program, ShadowFilter::Taps9);
    auto visibility = program.var(0.f);

    program.ifThen(dot(unitNormal, towardsSun) > 0.f,
                   [&]
                   {
                       visibility = sampleShadow(
                           program, cascades, filter, world, unitNormal);
                   });

    return visibility.get();
}
} // namespace blendiny::Render
