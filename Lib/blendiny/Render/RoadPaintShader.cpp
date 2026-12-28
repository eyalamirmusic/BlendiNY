#include "RoadPaintShader.h"

#include "DepthLift.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto nearestDepth = 0.1f;
constexpr auto roughnessOfPaint = 0.69f;

// How many times its true size a stroke is drawn to stay a pixel wide. It fades
// out where it would need between this and thinnestStretch.
constexpr auto largestStretch = 4.f;
constexpr auto thinnestStretch = 8.f;

// The depth test sees the paint this many metres above where it is drawn. The
// second part covers corners snapped to a fraction of a pixel.
constexpr auto depthLift = 0.01f;
constexpr auto depthLiftInPixels = 0.01f;

Float3 alongSlope(const Float& x, const Float& z, const Float3& normal)
{
    auto rise = (normal.x() * x + normal.z() * z) / normal.y();
    return normalize(float3(x, 0.f - rise, z));
}
} // namespace

RoadPaintShader::RoadPaintShader()
{
    compile();
}

void RoadPaintShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye, imageSize, symbols, symbolSampler)
    light.visit(visitor);
    shadow.visit(visitor);
}

Float RoadPaintShader::pixelsPerMetre(const Float4& clipPosition,
                                      const Float3& direction) const
{
    auto depth = max(clipPosition.w(), nearestDepth);
    auto step = viewProjection * float4(direction, 0.f);
    auto stepOnScreen = (step.xy() - clipPosition.xy() * (step.w() / depth)) / depth;

    return length(stepOnScreen * imageSize) * 0.5f;
}

Float RoadPaintShader::pixelsPerRadian()
{
    auto zero = constant(0.f);
    auto one = constant(1.f);

    auto heightOnScreen = [&](const Float3& axis)
    { return (viewProjection * float4(axis, 0.f)).y(); };

    auto zoom = length(float3(heightOnScreen(float3(one, zero, zero)),
                              heightOnScreen(float3(zero, one, zero)),
                              heightOnScreen(float3(zero, zero, one))));

    return zoom * imageSize.y() * 0.5f;
}

void RoadPaintShader::define()
{
    auto pieceInput = [&](auto member)
    { return instanceInput(member, roadPaintInstanceSlot); };

    auto corner = vertexInput(&RoadPaintVertex::corner);
    auto strokeCentre = pieceInput(&RoadPaintPiece::strokeCentre);
    auto direction = pieceInput(&RoadPaintPiece::direction);
    auto strokeSize = pieceInput(&RoadPaintPiece::strokeSize);
    auto colourAndSymbol = pieceInput(&RoadPaintPiece::colourAndSymbol);
    auto normal = normalFromOctahedral(pieceInput(&RoadPaintPiece::normal));
    auto alongOfCorner = dot(corner, pieceInput(&RoadPaintPiece::along));
    auto acrossOfCorner = dot(corner, pieceInput(&RoadPaintPiece::across));
    auto riseOfCorner = dot(corner, pieceInput(&RoadPaintPiece::rise));

    auto fromCentre = float2(alongOfCorner * roadPaintReach,
                             (acrossOfCorner - 0.5f) * strokeSize.y());
    auto position =
        strokeCentre
        + float3(direction.x() * fromCentre.x() + direction.y() * fromCentre.y(),
                 riseOfCorner * roadPaintRise,
                 direction.y() * fromCentre.x() - direction.x() * fromCentre.y());

    auto along = alongSlope(direction.x(), direction.y(), normal);
    auto across = alongSlope(direction.y(), 0.f - direction.x(), normal);
    auto trueClipPosition = viewProjection * float4(position, 1.f);

    auto stretchToOnePixel = [&](const Float3& axis, const Float& size)
    {
        auto pixels = size * pixelsPerMetre(trueClipPosition, axis);
        auto stretch = clamp(1.f / max(pixels, 1e-4f), 1.f, thinnestStretch);
        return select(trueClipPosition.w() > nearestDepth, stretch, 1.f);
    };

    auto neededStretch = float2(stretchToOnePixel(along, strokeSize.x()),
                                stretchToOnePixel(across, strokeSize.y()));
    auto stretch = min(neededStretch, largestStretch);
    auto drawnPosition = position + along * (fromCentre.x() * (stretch.x() - 1.f))
                         + across * (fromCentre.y() * (stretch.y() - 1.f));

    auto clipPosition = viewProjection * float4(drawnPosition, 1.f);
    auto metresPerPixel = max(clipPosition.w(), 0.f) / pixelsPerRadian();
    auto lift = depthLift + depthLiftInPixels * metresPerPixel;
    auto depthScale = depthScaleOf(lift, dot(normal, eye - drawnPosition));
    setPosition(float4(clipPosition.x(),
                       clipPosition.y(),
                       clipPosition.z() * depthScale,
                       clipPosition.w()));

    auto surfaceNormal = normalize(varying(normal));
    auto albedo = varying(linearFromSrgb(colourAndSymbol.xyz()));

    constexpr auto fullByte = 255.f;
    auto symbol = varying(colourAndSymbol.w() * fullByte);
    auto placeInSymbol = varying(float2(
        1.f - acrossOfCorner, 0.5f - fromCentre.x() / max(strokeSize.x(), 1e-3f)));

    auto viewDepth = varying(clipPosition.w());
    auto distance = varying(length(eye - position));
    auto stretchHere = varying(stretch);
    auto neededHere = varying(max(neededStretch.x(), neededStretch.y()));
    auto place = varying(drawnPosition);
    auto sunVisibility =
        shadow.sunVisibility(*this, place, surfaceNormal, light.towardsSun);

    auto radiance =
        light.diffuse(albedo, surfaceNormal, sunVisibility)
        + light.sunHighlight(
            surfaceNormal, place, constant(roughnessOfPaint), sunVisibility);

    auto symbolLayer = toInt(symbol + 0.5f);
    auto symbolCoverage =
        sample(symbols, symbolSampler, placeInSymbol, symbolLayer).x();
    auto coverage = symbolCoverage / (stretchHere.x() * stretchHere.y());
    auto wideEnough = 1.f - smoothstep(largestStretch, thinnestStretch, neededHere);
    auto nearEnough = 1.f - smoothstep(nearestFadingPaint, farthestPaint, distance);

    setFragment(float4(light.throughAir(radiance, place, viewDepth),
                       coverage * wideEnough * nearEnough));
}
} // namespace blendiny::Render
