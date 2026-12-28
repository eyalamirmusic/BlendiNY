#include "ParapetShader.h"

#include "GroundCover.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
struct PlacedParapet
{
    PlacedParapet(EACPModels::Blocks::ComposedProgram& program, const Float3& eye)
        : from(program.instanceInput(&ParapetInstance::from, parapetInstanceSlot))
        , to(program.instanceInput(&ParapetInstance::to, parapetInstanceSlot))
        , roofHeight(program.instanceInput(&ParapetInstance::roofHeight,
                                           parapetInstanceSlot))
        , colourAndHeight(program.instanceInput(&ParapetInstance::colourAndHeight,
                                                parapetInstanceSlot))
        , along(normalize(to - from))
        , inwards(float2(along.y(), 0.f - along.x()))
        , size(sizeSeenFrom(eye))
    {
    }

    Float sizeSeenFrom(const Float3& eye) const
    {
        constexpr auto shrinkingMetres = farthestParapet - parapetShrinkStart;

        auto middle = (from + to) * 0.5f;
        auto distance = length(float3(middle.x(), roofHeight, middle.y()) - eye);
        return clamp(
            (farthestParapet - distance) * (1.f / shrinkingMetres), 0.f, 1.f);
    }

    Float3 pointAt(const Float3& corner) const
    {
        auto onRoof = from + (to - from) * corner.x()
                      + inwards * (corner.z() * size * parapetThickness);
        auto height = colourAndHeight.w() * corner.y() * size;

        return float3(onRoof.x(), roofHeight + height, onRoof.y());
    }

    Float3 worldNormalOf(const Float3& normal) const
    {
        auto level = along * normal.x() + inwards * normal.z();
        return float3(level.x(), normal.y(), level.y());
    }

    Float2 from;
    Float2 to;
    Float roofHeight;
    Float4 colourAndHeight;
    Float2 along;
    Float2 inwards;
    Float size;
};
} // namespace

ParapetShader::ParapetShader()
{
    compile();
}

void ParapetShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye)
    light.visit(visitor);
    shadow.visit(visitor);
}

void ParapetShader::define()
{
    auto corner = vertexInput(&ParapetVertex::corner);
    auto cornerNormal = normalFromOctahedral(vertexInput(&ParapetVertex::normal));
    auto parapet = PlacedParapet {*this, eye};

    auto position = parapet.pointAt(corner);
    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(clipPosition);

    auto surfaceNormal = normalize(varying(parapet.worldNormalOf(cornerNormal)));
    auto albedo = varying(linearFromSrgb(parapet.colourAndHeight.xyz()));
    auto viewDepth = varying(clipPosition.w());
    auto place = varying(position);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);

    auto roughness = constant(roughnessOf(GroundCover::None));
    auto radiance =
        light.diffuse(albedo, surfaceNormal, sunVisibility)
        + light.sunHighlight(surfaceNormal, place, roughness, sunVisibility);

    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}

ParapetCasterShader::ParapetCasterShader()
{
    compile();
}

void ParapetCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection, eye)
}

void ParapetCasterShader::define()
{
    auto corner = vertexInput(&ParapetVertex::corner);
    auto parapet = PlacedParapet {*this, eye};

    setPosition(lightViewProjection * float4(parapet.pointAt(corner), 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
