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
    cobbles.visit(visitor);
    ground.visitWithoutSamplers(visitor);
}

void MeshShader::define()
{
    auto position = vertexInput(&MeshVertex::position);
    auto normal = vertexInput(&MeshVertex::normal);
    auto colour = vertexInput(&MeshVertex::colour);

    auto world = placement * float4(position, 1.f);
    auto worldNormal =
        placement * float4(GroundPatterns::normalFrom(normal, colour.w()), 0.f);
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
    auto cover = varying(colour.w());
    auto placeFromEye = varying(fromEye);
    auto roughnessAndHighlight =
        varying(GroundPatterns::roughnessAndHighlight(colour.w()));
    auto bare = GroundFinish {varying(linearFromSrgb(colour.xyz()), insideTriangle),
                              surfaceNormal,
                              roughnessAndHighlight.x(),
                              constant(0.f)};
    auto onSlab = varying(GroundPatterns::onSlabFrom(normal, colour.w()));
    auto patterned =
        ground.laidOver(*this, bare, cover, place, placeFromEye, onSlab);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);

    auto finish = cobbles.laidOver(
        *this, patterned, cover, place, placeFromEye, ground.groundScans());
    auto radiance = light.partlyMetal(finish.albedo,
                                      finish.metalness,
                                      finish.unitNormal,
                                      place,
                                      finish.roughness,
                                      sunVisibility,
                                      roughnessAndHighlight.y());

    setFragment(float4(light.throughAir(radiance, place, viewDepth), 1.f));
}
} // namespace blendiny::Render
