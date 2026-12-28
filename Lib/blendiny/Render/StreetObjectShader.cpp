#include "StreetObjectShader.h"

#include "ScreenDither.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

PlacedStreetObjectVertex::PlacedStreetObjectVertex(ComposedProgram& program,
                                                   const Float3& eye)
{
    // Of the distance at which nothing is left.
    constexpr auto dissolvingShare = 0.13f;

    auto point = program.vertexInput(&StreetObjectVertex::position);
    auto foot =
        program.instanceInput(&StreetObjectInstance::foot, streetObjectInstanceSlot);
    auto numbers = program.instanceInput(&StreetObjectInstance::yawFadeEndAndSlope,
                                         streetObjectInstanceSlot);
    auto yaw = numbers.x();
    auto fadeEnd = numbers.y();
    auto slope = numbers.zw();

    footHeight = foot.y();
    cosine = cos(yaw);
    sine = sin(yaw);
    shownShare = clamp(
        (fadeEnd - length(foot - eye)) / (fadeEnd * dissolvingShare), 0.f, 1.f);

    auto rise = dot(point.xz(), slope);
    auto onSlope = float3(point.x(), point.y() + rise, point.z());
    position = foot + turned(onSlope) * select(shownShare > 0.f, 1.f, 0.f);
}

Float3 PlacedStreetObjectVertex::turned(const Float3& vector) const
{
    return float3(vector.x() * cosine + vector.z() * sine,
                  vector.y(),
                  vector.z() * cosine - vector.x() * sine);
}

StreetObjectShader::StreetObjectShader()
{
    compile();
}

void StreetObjectShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye)
    light.visit(visitor);
    shadow.visit(visitor);
}

void StreetObjectShader::define()
{
    auto vertex = PlacedStreetObjectVertex {*this, eye};
    auto ownColour = vertexInput(&StreetObjectVertex::colour);
    auto tint = instanceInput(&StreetObjectInstance::tint, streetObjectInstanceSlot);
    auto normal = normalFromOctahedral(vertexInput(&StreetObjectVertex::normal));
    auto clipPosition = viewProjection * float4(vertex.position, 1.f);
    setPosition(clipPosition);

    auto colour = linearFromSrgb(mix(ownColour.xyz(), tint.xyz(), ownColour.w()));
    auto positionAndDepth = varying(float4(vertex.position, clipPosition.w()));
    auto turnedNormal = varying(vertex.turned(normal));
    auto colourAndShare =
        varying(float4(colour, vertex.shownShare), Interpolation::flat());

    setDiscardBelow(colourAndShare.w() - ditherAt(fragmentCoordinate().xy()), 0.f);

    auto position = positionAndDepth.xyz();
    auto surfaceNormal = normalize(turnedNormal);
    auto sunVisibility =
        shadow.sunVisibility(*this, position, surfaceNormal, light.towardsSun);
    auto roughness = constant(roughnessOfStreetFurniture);
    auto radiance =
        light.diffuse(colourAndShare.xyz(), surfaceNormal, sunVisibility)
        + light.sunHighlight(surfaceNormal, position, roughness, sunVisibility);

    setFragment(
        float4(light.throughAir(radiance, position, positionAndDepth.w()), 1.f));
}

StreetObjectCasterShader::StreetObjectCasterShader()
{
    compile();
}

void StreetObjectCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection, eye)
}

void StreetObjectCasterShader::define()
{
    auto vertex = PlacedStreetObjectVertex {*this, eye};
    auto height = mix(vertex.footHeight, vertex.position.y(), vertex.shownShare);
    auto position = float3(vertex.position.x(), height, vertex.position.z());

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
