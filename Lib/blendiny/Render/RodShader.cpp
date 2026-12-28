#include "RodShader.h"

#include "VertexDecoding.h"

#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
// One rod in the vertex stage, turned towards whoever looks at it.
struct TurnedRod
{
    explicit TurnedRod(ComposedProgram& program)
        : start(program.instanceInput(&RodInstance::start, rodInstanceSlot))
        , end(program.instanceInput(&RodInstance::end, rodInstanceSlot))
        , colourAndShape(
              program.instanceInput(&RodInstance::colourAndShape, rodInstanceSlot))
        , thicknesses(
              program.instanceInput(&RodInstance::thicknesses, rodInstanceSlot))
        , isSquare(colourAndShape.w() > 0.5f)
        , along(normalize(end - start))
        , side(normalFromOctahedral(
              program.instanceInput(&RodInstance::facing, rodInstanceSlot)))
        , towardsViewer(side)
        , right(side)
        , up(side)
    {
    }

    // `direction` can have any length.
    void turnTowards(const Float3& direction)
    {
        constexpr auto shortest = 1e-3f;

        auto across = direction - along * dot(direction, along);
        auto distance = length(across);
        towardsViewer =
            select(distance > shortest, across / max(distance, shortest), side);
        right = select(isSquare, side, cross(towardsViewer, along));
        up = cross(along, right);
    }

    Float3 around(const Float2& place) const
    {
        return right * place.x() + up * place.y();
    }

    Float3 start;
    Float3 end;
    Float4 colourAndShape;
    Float2 thicknesses;
    Bool isSquare;
    Float3 along;
    Float3 side;
    Float3 towardsViewer;
    Float3 right;
    Float3 up;
};

// Averages over the width of a rod as the viewer sees it, in full sun.
struct AveragedRodLight
{
    AveragedRodLight(ComposedProgram& program,
                     const TurnedRod& rod,
                     const LightUniforms& light)
        : sun(float3(program.constant(0.f), 0.f, 0.f))
        , sky(sun)
    {
        constexpr auto smallestDivisor = 1e-4f;
        auto unshadowed = program.constant(1.f);
        auto weights = program.constant(0.f);

        for (auto index = 0; index < rodSides; ++index)
        {
            auto normal = normalOfStrip(program, rod, index);
            auto weight =
                select(rod.isSquare, max(dot(normal, rod.towardsViewer), 0.f), 1.f);

            sun = sun + light.sunIrradiance(normal, unshadowed) * weight;
            sky = sky + light.skyIrradiance(normal) * weight;
            weights = weights + weight;
        }

        sun = sun / max(weights, smallestDivisor);
        sky = sky / max(weights, smallestDivisor);
    }

    // Of one of four strips of a round rod that look equally wide, or one side of a
    // square rod.
    static Float3
        normalOfStrip(ComposedProgram& program, const TurnedRod& rod, int index)
    {
        const auto across = ((float) index + 0.5f) / (0.5f * rodSides) - 1.f;
        const auto towards = std::sqrt(1.f - across * across);

        constexpr auto sides = std::array {
            Vec2 {1.f, 0.f}, Vec2 {0.f, 1.f}, Vec2 {-1.f, 0.f}, Vec2 {0.f, -1.f}};
        const auto& side = sides[index];

        return rod.around(select(rod.isSquare,
                                 float2(program.constant(side.x), side.y),
                                 float2(program.constant(across), towards)));
    }

    Float3 sun;
    Float3 sky;
};
} // namespace

RodShader::RodShader(RodPart partToDraw)
    : part(partToDraw)
{
    compile();
}

void RodShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye, pixelSize)
    light.visit(visitor);
    shadow.visit(visitor);
}

void RodShader::define()
{
    // Pixels. Thinner rods show the light averaged over their width, since the few
    // pixels across them would hit another part of it at every step along them.
    constexpr auto roundingStart = 3.f;
    constexpr auto roundingEnd = 6.f;

    auto rod = TurnedRod {*this};
    rod.turnTowards(eye - rod.start);

    auto thicknessAt = [&](const Float3& point)
    {
        auto eased = smoothstep(
            rodThicknessEaseStart, rodThicknessEaseEnd, length(point - eye));
        return mix(rod.thicknesses.x(), rod.thicknesses.y(), eased);
    };

    auto depthAt = [&](const Float3& point)
    { return (viewProjection * float4(point, 1.f)).w(); };

    auto isInPart = [&](const Float& excessHere)
    { return part == RodPart::Solid ? excessHere >= 0.f : excessHere < 0.f; };

    // Both change evenly along the rod, so the two parts meet in one place at most.
    auto thicknessAtEnds = float2(thicknessAt(rod.start), thicknessAt(rod.end));
    auto depthAtEnds = float2(depthAt(rod.start), depthAt(rod.end));
    auto narrowest = pixelSize * narrowestRod;
    auto excess = thicknessAtEnds - depthAtEnds * narrowest;
    auto change = excess.x() - excess.y();
    auto meetingPlace = excess.x() / select(change == 0.f, 1.f, change);

    auto cornerEnd = vertexInput(&RodVertex::end);
    auto excessAtCorner = mix(excess.x(), excess.y(), cornerEnd);
    auto isShown = (isInPart(excess.x()) || isInPart(excess.y()))
                   && max(thicknessAtEnds.x(), thicknessAtEnds.y()) > 0.f;
    auto placeAlong = select(isInPart(excessAtCorner), cornerEnd, meetingPlace);

    auto thickness = mix(thicknessAtEnds.x(), thicknessAtEnds.y(), placeAlong);
    auto depthOfAxis = mix(depthAtEnds.x(), depthAtEnds.y(), placeAlong);
    auto drawnThickness = max(thickness, depthOfAxis * narrowest);

    auto roundPlace = vertexInput(&RodVertex::roundPlace);
    auto place =
        select(rod.isSquare, vertexInput(&RodVertex::squarePlace), roundPlace);
    auto normalPlace =
        select(rod.isSquare, vertexInput(&RodVertex::squareNormal), roundPlace);

    auto position =
        mix(rod.start, rod.end, placeAlong)
        + rod.around(place) * (0.5f * drawnThickness * select(isShown, 1.f, 0.f));
    auto clipPosition = viewProjection * float4(position, 1.f);
    setPosition(select(isShown, clipPosition, float4(constant(0.f), 0.f, 0.f, 1.f)));

    auto averaged = AveragedRodLight {*this, rod, light};
    auto averagedSun = varying(averaged.sun);
    auto averagedSky = varying(averaged.sky);
    auto albedo = varying(linearFromSrgb(rod.colourAndShape.xyz()));
    auto positionAndDepth = varying(float4(position, clipPosition.w()));
    auto surfaceNormal = normalize(varying(rod.around(normalPlace)));
    auto trueAndDrawnThickness = varying(float2(thickness, drawnThickness));

    auto world = positionAndDepth.xyz();
    auto viewDepth = positionAndDepth.w();
    auto pixelsAcross = trueAndDrawnThickness.y() / (viewDepth * pixelSize);
    auto roundness = smoothstep(roundingStart, roundingEnd, pixelsAcross);

    auto shadowNormal =
        select(pixelsAcross < roundingEnd, light.towardsSun, surfaceNormal);
    auto sunVisibility =
        shadow.sunVisibility(*this, world, shadowNormal, light.towardsSun);

    auto asSeenClose = light.diffuse(albedo, surfaceNormal, sunVisibility)
                       + light.sunHighlight(surfaceNormal,
                                            world,
                                            constant(roughnessOfStreetFurniture),
                                            sunVisibility);
    auto asSeenFar = albedo * (averagedSun * sunVisibility + averagedSky)
                     * std::numbers::inv_pi_v<float>;
    auto radiance = mix(asSeenFar, asSeenClose, roundness);

    auto opacity =
        part == RodPart::Solid
            ? constant(1.f)
            : clamp(trueAndDrawnThickness.x() / trueAndDrawnThickness.y(), 0.f, 1.f);

    setFragment(float4(light.throughAir(radiance, world, viewDepth), opacity));
}

RodCasterShader::RodCasterShader()
{
    compile();
}

void RodCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection)
}

void RodCasterShader::define()
{
    auto depthAlong = [&](float x, float y, float z)
    { return (lightViewProjection * float4(constant(x), y, z, 0.f)).z(); };

    auto awayFromSun = float3(depthAlong(1.f, 0.f, 0.f),
                              depthAlong(0.f, 1.f, 0.f),
                              depthAlong(0.f, 0.f, 1.f));

    auto rod = TurnedRod {*this};
    rod.turnTowards(0.f - normalize(awayFromSun));

    auto place = select(rod.isSquare,
                        vertexInput(&RodVertex::squarePlace),
                        vertexInput(&RodVertex::roundPlace));
    auto position = mix(rod.start, rod.end, vertexInput(&RodVertex::end))
                    + rod.around(place) * (0.5f * rod.thicknesses.x());

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
