#include "MeshShader.h"

#include "DepthLift.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
// Metres. More than a strip strays from the surface under it, and less than road
// paint is lifted.
constexpr auto depthLiftOfStrips = 0.006f;
} // namespace

MeshShader::MeshShader()
{
    compile();
}

void MeshShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, placement)
    light.visit(visitor);
    shadow.visit(visitor);
    ground.visit(visitor);
}

void MeshShader::define()
{
    auto position = vertexInput(&MeshVertex::position);
    auto normal = vertexInput(&MeshVertex::normal);
    auto colour = vertexInput(&MeshVertex::colour);

    auto world = placement * float4(position, 1.f);
    auto worldNormal = placement * float4(normalFromOctahedral(normal), 0.f);
    auto clipPosition = viewProjection * world;
    auto fromEye = world.xyz() - light.eye;
    auto depthScale =
        depthScaleOf(GroundPatterns::liesOnGround(colour.w()) * depthLiftOfStrips,
                     0.f - dot(worldNormal.xyz(), fromEye));
    setPosition(float4(clipPosition.x(),
                       clipPosition.y(),
                       clipPosition.z() * depthScale,
                       clipPosition.w()));

    auto surfaceNormal = normalize(varying(worldNormal.xyz()));
    auto viewDepth = varying(clipPosition.w());
    auto place = varying(world.xyz());
    auto albedo = ground.laidOver(*this,
                                  varying(linearFromSrgb(colour.xyz())),
                                  varying(colour.w()),
                                  place,
                                  varying(fromEye),
                                  surfaceNormal);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);

    auto finish = varying(GroundPatterns::roughnessAndHighlight(colour.w()));
    auto radiance =
        light.diffuse(albedo, surfaceNormal, sunVisibility)
        + light.sunHighlight(
            surfaceNormal, place, finish.x(), sunVisibility * finish.y());

    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}
} // namespace blendiny::Render
