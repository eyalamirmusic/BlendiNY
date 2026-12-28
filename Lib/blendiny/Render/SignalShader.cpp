#include "SignalShader.h"

#include "ScreenDither.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;
using Traffic::SignalLight;

namespace
{
// A second head on a bracket sits this much higher than the first.
constexpr auto secondBracketRise = 0.086f;

Bool isMount(const UInt4& parts, SignalMount wanted)
{
    return parts.x() == (unsigned) wanted;
}

Bool isSecondHead(const UInt4& parts)
{
    return parts.y() == 1u;
}

UInt lampOf(const UInt4& parts)
{
    return parts.z();
}

Bool takesSteel(const UInt4& parts)
{
    return parts.w() == (unsigned) SignalFinish::Steel;
}

Bool hasSignalBit(const UInt& state, unsigned bit)
{
    return (state & bit) != 0u;
}

Bool hasHeadBit(const UInt& state, const UInt4& parts, unsigned firstHeadBit)
{
    return select(isSecondHead(parts),
                  hasSignalBit(state, firstHeadBit << 1),
                  hasSignalBit(state, firstHeadBit));
}
} // namespace

PlacedSignalVertex::PlacedSignalVertex(ComposedProgram& program, const Float3& eye)
{
    auto point = program.vertexInput(&SignalVertex::position);
    parts = program.vertexInput(&SignalVertex::parts);

    auto foot = program.instanceInput(&SignalInstance::foot, signalInstanceSlot);
    auto anglesAndState =
        program.instanceInput(&SignalInstance::anglesAndState, signalInstanceSlot);
    auto reachesAndArm =
        program.instanceInput(&SignalInstance::reachesAndArm, signalInstanceSlot);

    state = anglesAndState.w();
    footHeight = foot.y();
    shownShare = clamp((signalFadeEnd - length(foot - eye))
                           / (signalFadeEnd - signalFadeStart),
                       0.f,
                       1.f);

    auto headYaw =
        select(isSecondHead(parts), anglesAndState.z(), anglesAndState.y());
    auto yaw = toFloat(select(
                   isMount(parts, SignalMount::Pole), anglesAndState.x(), headYaw))
               * signalRadiansPerStep;
    cosine = cos(yaw);
    sine = sin(yaw);

    place(point, foot, reachesAndArm);
}

void PlacedSignalVertex::place(const Float3& point,
                               const Float3& foot,
                               const Float4& reachesAndArm)
{
    auto isPole = isMount(parts, SignalMount::Pole);
    auto isMastArm = isMount(parts, SignalMount::MastArm);
    auto isBracket = isMount(parts, SignalMount::Bracket);
    auto isHead = isMount(parts, SignalMount::Head);

    auto reach = select(isSecondHead(parts), reachesAndArm.y(), reachesAndArm.x());
    auto forward = reachesAndArm.z();
    auto lift = reachesAndArm.w();

    auto hasArm = hasSignalBit(state, SignalState::hasMastArm);
    auto hasHead = hasHeadBit(state, parts, SignalState::hasFirstHead);
    auto hangs = hasArm && !isSecondHead(parts);

    mountAxis = select(isMastArm,
                       float2(reach, forward) * (1.f / MastArm::length),
                       float2(select(isBracket, sign(reach), 1.f), 0.f));

    auto along = point.x() * select(isBracket, abs(reach), 1.f);
    auto level =
        mountAxis * along + float2(0.f - mountAxis.y(), mountAxis.x()) * point.z();

    auto isUpperPole = isPole && point.y() > poleStretchesAbove;
    auto mastTop = lift + mastPoleTop;
    auto poleRise =
        select(isUpperPole && hasArm, lift + (mastPoleTop - shortPoleTop), 0.f);
    auto headRise =
        select(hangs,
               lift + hangingHeadRise,
               select(hasArm || !isSecondHead(parts), 0.f, secondBracketRise));
    auto rise = select(isPole, poleRise, select(isMastArm, mastTop, headRise));

    auto fromFoot = float3(level.x() + select(isHead, reach, 0.f),
                           point.y() + rise,
                           level.y() + select(isHead && hangs, forward, 0.f));

    auto belongs = isPole || (isMastArm && hasArm) || (isHead && hasHead)
                   || (isBracket && hasHead && !hangs);
    auto isShown = belongs && shownShare > 0.f;

    auto eastwards = fromFoot.x() * cosine + fromFoot.z() * sine;
    auto southwards = fromFoot.z() * cosine - fromFoot.x() * sine;
    position =
        foot
        + float3(eastwards, fromFoot.y(), southwards) * select(isShown, 1.f, 0.f);
}

Float3 PlacedSignalVertex::turned(const Float3& vector) const
{
    auto level = mountAxis * vector.x()
                 + float2(0.f - mountAxis.y(), mountAxis.x()) * vector.z();

    return float3(level.x() * cosine + level.y() * sine,
                  vector.y(),
                  level.y() * cosine - level.x() * sine);
}

SignalShader::SignalShader()
{
    compile();
}

void SignalShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection, eye, crosstownLamp, uptownLamp)
    light.visit(visitor);
    shadow.visit(visitor);
}

void SignalShader::define()
{
    // Brighter lamps lose their colour in the tone curve.
    constexpr auto lampBrightness = 0.85f;

    auto vertex = PlacedSignalVertex {*this, eye};
    auto ownColour = vertexInput(&SignalVertex::colour);
    auto normal = normalFromOctahedral(vertexInput(&SignalVertex::normal));
    auto clipPosition = viewProjection * float4(vertex.position, 1.f);
    setPosition(clipPosition);

    auto lamp = lampOf(vertex.parts);
    auto isUptown =
        hasHeadBit(vertex.state, vertex.parts, SignalState::firstHeadIsUptown);
    auto shownLamp = select(isUptown, uptownLamp, crosstownLamp);
    auto isLit = lamp != (unsigned) noSignalLamp && lamp == shownLamp;

    auto unlitColour =
        select(takesSteel(vertex.parts), steelColour(vertex.state), ownColour.xyz());
    auto colour = linearFromSrgb(select(isLit, litLampColour(lamp), unlitColour));

    auto positionAndDepth = varying(float4(vertex.position, clipPosition.w()));
    auto normalAndGlow =
        varying(float4(vertex.turned(normal), select(isLit, 1.f, 0.f)));
    auto colourAndShare =
        varying(float4(colour, vertex.shownShare), Interpolation::flat());

    setDiscardBelow(colourAndShare.w() - ditherAt(fragmentCoordinate().xy()), 0.f);

    auto position = positionAndDepth.xyz();
    auto surfaceNormal = normalize(normalAndGlow.xyz());
    auto sunVisibility =
        shadow.sunVisibility(*this, position, surfaceNormal, light.towardsSun);

    auto roughness = constant(roughnessOfStreetFurniture);
    auto sunlit =
        light.diffuse(colourAndShare.xyz(), surfaceNormal, sunVisibility)
        + light.sunHighlight(surfaceNormal, position, roughness, sunVisibility);

    // The sun would wash out the colour of a lit lamp.
    auto radiance =
        mix(sunlit, colourAndShare.xyz() * lampBrightness, normalAndGlow.w());

    setFragment(
        float4(light.throughAir(radiance, position, positionAndDepth.w()), 1.f));
}

Float3 SignalShader::colourOf(std::uint32_t rgb)
{
    const auto colour = Color::fromRGB(rgb);
    return float3(constant(colour.r), constant(colour.g), constant(colour.b));
}

Float3 SignalShader::steelColour(const UInt& state)
{
    return select(hasSignalBit(state, SignalState::steelIsDark),
                  colourOf(0x676d6b),
                  select(hasSignalBit(state, SignalState::steelIsMiddle),
                         colourOf(0xb6b6b0),
                         colourOf(0xc5c6c1)));
}

Float3 SignalShader::litLampColour(const UInt& lamp)
{
    return select(lamp == (unsigned) signalLampOf(SignalLight::Red),
                  colourOf(0xed2008),
                  select(lamp == (unsigned) signalLampOf(SignalLight::Yellow),
                         colourOf(0xff9d0a),
                         colourOf(0x0affab)));
}

SignalCasterShader::SignalCasterShader()
{
    compile();
}

void SignalCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection, eye)
}

void SignalCasterShader::define()
{
    auto vertex = PlacedSignalVertex {*this, eye};
    auto height = mix(vertex.footHeight, vertex.position.y(), vertex.shownShare);
    auto position = float3(vertex.position.x(), height, vertex.position.z());

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
