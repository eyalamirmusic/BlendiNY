#include "CarShader.h"

#include "ScreenDither.h"
#include "VertexDecoding.h"

#include <cstddef>

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
template <auto Member>
constexpr auto carOffsetInShader =
    StructLayout<CarVertexFields>::template offsetOf<Member>();

static_assert(StructLayout<CarVertexFields>::stride == sizeof(CarVertex));
static_assert(carOffsetInShader<&CarVertexFields::normal>
              == offsetof(CarVertex, normal));
static_assert(carOffsetInShader<&CarVertexFields::colour>
              == offsetof(CarVertex, colour));
static_assert(carOffsetInShader<&CarVertexFields::part>
              == offsetof(CarVertex, part));
static_assert(carOffsetInShader<&CarVertexFields::axleX>
              == offsetof(CarVertex, axle));

Bool isPart(const UInt& part, CarPart wanted)
{
    return part == (unsigned) wanted;
}

Bool has(const UInt& state, unsigned bit)
{
    return (state & bit) != 0u;
}

Float angleIn(const UInt& packed)
{
    return toFloat(packed) * CarAngles::radiansPerStep;
}

// Plus x to the car's right, minus z to its front.
struct CarAxes
{
    CarAxes(const Float& heading, const Float& pitch)
    {
        auto towardsEast = sin(heading);
        auto towardsSouth = 0.f - cos(heading);
        auto rise = sin(pitch);
        auto level = cos(pitch);

        right = float3(0.f - towardsSouth, 0.f, towardsEast);
        up = float3(0.f - towardsEast * rise, level, 0.f - towardsSouth * rise);
        back = float3(
            0.f - towardsEast * level, 0.f - rise, 0.f - towardsSouth * level);
    }

    Float3 turned(const Float3& vector) const
    {
        return right * vector.x() + up * vector.y() + back * vector.z();
    }

    Float3 right;
    Float3 up;
    Float3 back;
};

// The top of a wheel moves towards the front.
Float3 rolled(const Float3& vector, const Float& angle)
{
    auto cosine = cos(angle);
    auto sine = sin(angle);

    return float3(vector.x(),
                  cosine * vector.y() + sine * vector.z(),
                  cosine * vector.z() - sine * vector.y());
}

// The front of a wheel moves to the left.
Float3 steered(const Float3& vector, const Float& angle)
{
    auto cosine = cos(angle);
    auto sine = sin(angle);

    return float3(cosine * vector.x() + sine * vector.z(),
                  vector.y(),
                  cosine * vector.z() - sine * vector.x());
}

// The right side moves up.
Float3 leaning(const Float3& vector, const Float& angle)
{
    auto cosine = cos(angle);
    auto sine = sin(angle);

    return float3(cosine * vector.x() - sine * vector.y(),
                  sine * vector.x() + cosine * vector.y(),
                  vector.z());
}
} // namespace

void CarShapeUniforms::visit(ShaderVisitor& visitor)
{
    visitor("carVertices", vertices);
    visitor("verticesPerCarShell", verticesPerShell);
    visitor("carBodyKind", bodyKind);
    visitor("carEye", eye);
}

void CarShapeUniforms::setBody(CarBodyKind kind, int shapeVerticesPerShell)
{
    bodyKind = (std::uint32_t) kind;
    verticesPerShell = (std::uint32_t) shapeVerticesPerShell;
}

PlacedCarVertex CarShapeUniforms::place(ComposedProgram& program,
                                        const UInt& vertexId) const
{
    auto middle = program.instanceInput(&CarInstance::position, carInstanceSlot);
    auto anglesAndState =
        program.instanceInput(&CarInstance::anglesAndState, carInstanceSlot);
    auto paint = program.instanceInput(&CarInstance::paint, carInstanceSlot);
    auto steeringAndRoll =
        program.instanceInput(&CarInstance::steeringAndRoll, carInstanceSlot)
        * std::numbers::pi_v<float>;

    auto heading = anglesAndState.x();
    auto pitch = anglesAndState.y();
    auto wheelTurn = anglesAndState.z();
    auto state = anglesAndState.w();

    auto shell = state & CarState::shellBits;
    auto shape = vertices[shell * verticesPerShell + vertexId];

    auto isSteered = isPart(shape.part, CarPart::SteeredWheel);
    auto isWheel = isPart(shape.part, CarPart::Wheel) || isSteered;
    auto wheelAngle = select(isWheel, angleIn(wheelTurn), 0.f);
    auto steering = select(isSteered, steeringAndRoll.x(), 0.f);

    auto inTheCar = [&](const Float3& vector)
    { return steered(rolled(vector, wheelAngle), steering); };

    auto axle = float3(shape.axleX, shape.axleY, shape.axleZ);
    auto point = axle + inTheCar(float3(shape.x, shape.y, shape.z) - axle);
    auto normal = inTheCar(normalFromOctahedral(unpackSnorm16x2(shape.normal)));

    auto distance = length(middle - eye);
    auto shownShare =
        clamp((carFadeEnd - distance) / (carFadeEnd - carFadeStart), 0.f, 1.f);
    auto detailedShare =
        clamp((carDetailEnd - distance) / (carDetailEnd - carDetailStart), 0.f, 1.f);

    auto isHiddenSign =
        isPart(shape.part, CarPart::TaxiSign) && !has(state, CarState::isTaxi);
    auto isBodyShown = select(bodyKind == (unsigned) CarBodyKind::Detailed,
                              detailedShare,
                              1.f - detailedShare)
                       > 0.f;
    auto isShown = shownShare > 0.f && isBodyShown && !isHiddenSign;

    auto axes = CarAxes {angleIn(heading), angleIn(pitch)};
    auto turned = [&](const Float3& vector)
    { return axes.turned(leaning(vector, steeringAndRoll.y())); };

    return {.position = middle + turned(point) * select(isShown, 1.f, 0.f),
            .unitNormal = turned(normal),
            .roadHeight = middle.y(),
            .colour = select(isPart(shape.part, CarPart::Paint),
                             paint.xyz(),
                             unpackUnorm8x4(shape.colour).xyz()),
            .part = shape.part,
            .state = state,
            .shownShare = shownShare,
            .detailedShare = detailedShare};
}

CarShader::CarShader()
{
    compile();
}

void CarShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection)
    shapes.visit(visitor);
    light.visit(visitor);
    shadow.visit(visitor);
}

void CarShader::define()
{
    constexpr auto flat = Interpolation::flat();

    auto vertex = shapes.place(*this, vertexId());
    auto clipPosition = viewProjection * float4(vertex.position, 1.f);
    setPosition(clipPosition);

    auto position = varying(vertex.position);
    auto surfaceNormal = normalize(varying(vertex.unitNormal));
    auto viewDepth = varying(clipPosition.w());
    auto colour = varying(vertex.colour, flat);
    auto part = varying(vertex.part, flat);
    auto state = varying(vertex.state, flat);

    // Pixels with a dither between the two are drawn.
    auto isDetailed = shapes.bodyKind == (unsigned) CarBodyKind::Detailed;
    auto shares =
        varying(float2(select(isDetailed, 0.f, vertex.detailedShare),
                       select(isDetailed, vertex.detailedShare, vertex.shownShare)),
                flat);
    auto dither = ditherAt(fragmentCoordinate().xy());
    setDiscardBelow(min(dither - shares.x(), shares.y() - dither), 0.f);

    auto sunVisibility =
        shadow.sunVisibility(*this, position, surfaceNormal, light.towardsSun);

    constexpr auto roughnessOfTrim = 0.6f;
    constexpr auto roughnessOfPaint = 0.27f;
    constexpr auto roughnessOfGlass = 0.14f;
    auto roughness = select(
        isPart(part, CarPart::Paint),
        roughnessOfPaint,
        select(isPart(part, CarPart::Glass), roughnessOfGlass, roughnessOfTrim));

    // Mirrored light would wash out the colours of the lamps.
    auto isLamp = part >= (unsigned) CarPart::HeadLamp
                  && part <= (unsigned) CarPart::RightIndicator;

    auto albedo = linearFromSrgb(colour);
    auto mirrored =
        light.sunHighlight(surfaceNormal, position, roughness, sunVisibility)
        + reflectionOn(part, albedo, surfaceNormal, position);
    auto radiance = light.diffuse(albedo, surfaceNormal, sunVisibility)
                    + mirrored * select(isLamp, 0.f, 1.f)
                    + lampRadianceOf(part, state);

    setFragment(float4(light.throughAir(radiance, position, viewDepth), 1.f));
}

Float3 CarShader::reflectionOn(const UInt& part,
                               const Float3& albedo,
                               const Float3& unitNormal,
                               const Float3& position) const
{
    auto towardsEye = normalize(light.eye - position);
    auto facing = dot(unitNormal, towardsEye);
    auto ray = unitNormal * (2.f * facing) - towardsEye;

    // Greyer than the sky that lights them. The darkest road is right below the car.
    auto daylight = light.skyLight.y();
    auto grey = float3(0.92f * daylight, 0.96f * daylight, 1.04f * daylight);
    auto road = grey * mix(0.04f, 0.13f, smoothstep(-0.81f, -0.18f, ray.y()));
    auto fronts = grey * 0.15f;
    auto above =
        mix(fronts, light.sky.airTowards(ray), smoothstep(0.1f, 0.5f, ray.y()));
    auto surroundings = mix(road, above, smoothstep(-0.31f, 0.007f, ray.y()));

    auto aside = 1.f - clamp(facing, 0.f, 1.f);
    auto glint = aside * aside * aside * aside;
    auto upwards = smoothstep(-0.68f, 0.41f, ray.y());
    auto brightness = 0.28f * albedo.x() + 0.64f * albedo.y() + 0.08f * albedo.z();
    auto darkness = 1.f - smoothstep(0.038f, 0.235f, brightness);

    auto inPaint =
        0.083f * (0.833f + 0.301f * upwards + 0.221f * darkness) + 0.451f * glint;
    auto inGlass = 0.22f * (0.71f + 1.93f * glint);
    auto inTrim = 0.012f + 0.1f * glint;

    return surroundings
           * select(isPart(part, CarPart::Paint),
                    inPaint,
                    select(isPart(part, CarPart::Glass), inGlass, inTrim));
}

Float3 CarShader::lampRadianceOf(const UInt& part, const UInt& state)
{
    constexpr auto headLamp = Vec3 {1.22f, 1.29f, 1.44f};
    constexpr auto brakeLamp = Vec3 {2.41f, 0.056f, 0.018f};
    constexpr auto indicator = Vec3 {2.6f, 0.95f, 0.05f};

    auto dark = constantColour({});
    auto litWhen = [&](CarPart lamp, unsigned bit, const Vec3& radiance)
    {
        return select(
            isPart(part, lamp) && has(state, bit), constantColour(radiance), dark);
    };

    return litWhen(CarPart::HeadLamp, CarState::lampsAreOn, headLamp)
           + litWhen(CarPart::TailLamp, CarState::isBraking, brakeLamp)
           + litWhen(CarPart::LeftIndicator, CarState::indicatesLeft, indicator)
           + litWhen(CarPart::RightIndicator, CarState::indicatesRight, indicator);
}

Float3 CarShader::constantColour(const Vec3& linear)
{
    return float3(constant(linear.x), constant(linear.y), constant(linear.z));
}

CarCasterShader::CarCasterShader()
{
    compile();
}

void CarCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection)
    shapes.visit(visitor);
}

void CarCasterShader::define()
{
    auto vertex = shapes.place(*this, vertexId());
    auto height = mix(vertex.roadHeight, vertex.position.y(), vertex.shownShare);
    auto isDetailed = shapes.bodyKind == (unsigned) CarBodyKind::Detailed;
    auto casts = isDetailed == (vertex.detailedShare > 0.5f);
    auto position = select(casts,
                           float3(vertex.position.x(), height, vertex.position.z()),
                           float3(0.f, constant(0.f), 0.f));

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
