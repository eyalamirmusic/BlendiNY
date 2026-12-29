// The colour, roughness and metalness of the glass are from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarGlassShader.h"

#include "CarGlass.h"
#include "CarReflection.h"
#include "ScreenDither.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

CarGlassShader::CarGlassShader()
{
    compile();
}

void CarGlassShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection)
    shapes.visit(visitor);
    light.visit(visitor);
    shadow.visit(visitor);
}

void CarGlassShader::define()
{
    constexpr auto flat = Interpolation::flat();
    constexpr auto roughness = 0.136f;
    constexpr auto metalness = 0.089f;
    constexpr auto clearGlassColour = 0x14272du;

    auto vertex = shapes.place(*this, vertexId());
    auto clipPosition = viewProjection * float4(vertex.position, 1.f);
    setPosition(clipPosition);

    auto position = varying(vertex.position);
    auto surfaceNormal = normalize(varying(vertex.unitNormal));
    auto viewDepth = varying(clipPosition.w());
    auto onPane = varying(vertex.onPane, insideTriangle);
    auto darkColour = varying(vertex.colour, flat);
    auto tintAndSide = varying(
        float2(vertex.glassTint,
               select(vertex.part == (unsigned) CarPart::GlassFromInside, 1.f, 0.f)),
        flat);
    auto detailedShare = varying(vertex.detailedShare, flat);

    setDiscardBelow(detailedShare - ditherAt(fragmentCoordinate().xy()), 0.f);

    auto sunVisibility =
        shadow.sunVisibility(*this, position, surfaceNormal, light.towardsSun);
    auto reflection = CarReflection {light, surfaceNormal, position};
    auto glass = CarGlass {{.tint = tintAndSide.x(),
                            .onPane = onPane,
                            .glint = reflection.glint,
                            .isSeenFromInside = tintAndSide.y(),
                            .edgeInPixel = fwidth(distanceFromPaneEdge(onPane))}};

    auto isOutside = 1.f - tintAndSide.y();
    auto highlight = light.sunHighlight(
                         surfaceNormal, position, constant(roughness), sunVisibility)
                     * isOutside;

    const auto clearColour = Color::fromRGB(clearGlassColour);
    auto clearAlbedo =
        linearFromSrgb(float3(constant(clearColour.r), clearColour.g, clearColour.b))
        * glass.colourShare * (1.f - metalness);

    auto clearRadiance = light.diffuse(clearAlbedo, surfaceNormal, sunVisibility)
                         + highlight + reflection.surroundings * glass.mirroredShare
                         + glass.edgeGlow;
    auto darkRadiance =
        light.diffuse(linearFromSrgb(darkColour), surfaceNormal, sunVisibility)
        + highlight + reflection.inDarkGlass();

    auto darkShare = smoothstep(
        carGlassFadeStart, carGlassFadeEnd, length(position - shapes.eye));

    setFragment(float4(light.throughAir(mix(clearRadiance, darkRadiance, darkShare),
                                        position,
                                        viewDepth),
                       mix(glass.opacity, 1.f, darkShare)));
}
} // namespace blendiny::Render
