#include "PersonShader.h"

#include "ScreenDither.h"
#include "VertexDecoding.h"

namespace blendiny::Render
{
using namespace eacp::GPU;
using EACPModels::Blocks::ComposedProgram;

namespace
{
static_assert(StructLayout<PersonBoneFields>::stride == sizeof(PersonBone));

struct BlendedBone
{
    BlendedBone(const PersonBoneFields& first,
                const PersonBoneFields& second,
                const Float& secondShare)
        : x(mix(first.x, second.x, secondShare))
        , y(mix(first.y, second.y, secondShare))
        , z(mix(first.z, second.z, secondShare))
    {
    }

    Float3 placed(const Float3& point) const
    {
        auto extended = float4(point, 1.f);
        return float3(dot(x, extended), dot(y, extended), dot(z, extended));
    }

    // By the cofactors, since bones stretch a body and slant its hem. Not of unit
    // length.
    Float3 turned(const Float3& normal) const
    {
        return float3(dot(cross(y.xyz(), z.xyz()), normal),
                      dot(cross(z.xyz(), x.xyz()), normal),
                      dot(cross(x.xyz(), y.xyz()), normal));
    }

    Float4 x;
    Float4 y;
    Float4 z;
};

// As Mat4::rotationY.
struct Heading
{
    explicit Heading(const Float& radians)
        : cosine(cos(radians))
        , sine(sin(radians))
    {
    }

    Float3 turned(const Float3& vector) const
    {
        return float3(vector.x() * cosine + vector.z() * sine,
                      vector.y(),
                      vector.z() * cosine - vector.x() * sine);
    }

    Float cosine;
    Float sine;
};
} // namespace

void PersonBonesUniforms::visit(ShaderVisitor& visitor)
{
    visitor("personBones", bones);
}

PlacedPersonVertex PersonBonesUniforms::place(ComposedProgram& program) const
{
    constexpr auto numBones = (unsigned) Pedestrians::numBones;
    constexpr auto numParts = (unsigned) Pedestrians::numPersonParts;

    auto foot = program.instanceInput(&PersonInstance::position, personInstanceSlot);
    auto heading = Heading {
        program.instanceInput(&PersonInstance::heading, personInstanceSlot)};
    auto shownShare =
        program.instanceInput(&PersonInstance::shownShare, personInstanceSlot);
    auto number =
        toUInt(program.instanceInput(&PersonInstance::number, personInstanceSlot));

    // In the order of PersonSkin.
    auto skin = program.vertexInput(&PersonVertex::skin);
    auto secondShare = toFloat(skin.z()) / (float) PersonSkin::wholeShare;
    auto bone = BlendedBone {bones[number * numBones + skin.x()],
                             bones[number * numBones + skin.y()],
                             secondShare};
    auto normal = normalFromOctahedral(program.vertexInput(&PersonVertex::normal));

    return {.position = foot
                        + heading.turned(bone.placed(
                            program.vertexInput(&PersonVertex::position))),
            .normal = heading.turned(bone.turned(normal)),
            .groundHeight = foot.y(),
            .shownShare = shownShare,
            .colourIndex = number * numParts + skin.w()};
}

PersonShader::PersonShader()
{
    compile();
}

void PersonShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, viewProjection)
    people.visit(visitor);
    visitor("personColours", colours);
    light.visit(visitor);
    shadow.visit(visitor);
}

void PersonShader::define()
{
    auto vertex = people.place(*this);
    auto clipPosition = viewProjection * float4(vertex.position, 1.f);
    setPosition(clipPosition);

    auto rootOfColour = unpackUnorm8x4(colours[vertex.colourIndex]).xyz();
    auto positionAndDepth = varying(float4(vertex.position, clipPosition.w()));
    auto normal = varying(vertex.normal);
    auto colourAndShare =
        varying(float4(rootOfColour * rootOfColour, vertex.shownShare),
                Interpolation::flat());

    setDiscardBelow(colourAndShare.w() - ditherAt(fragmentCoordinate().xy()), 0.f);

    auto position = positionAndDepth.xyz();
    auto surfaceNormal = normalize(normal);
    auto sunVisibility =
        shadow.sunVisibility(*this, position, surfaceNormal, light.towardsSun);
    auto radiance =
        light.diffuse(colourAndShare.xyz(), surfaceNormal, sunVisibility);

    setFragment(
        float4(light.throughAir(radiance, position, positionAndDepth.w()), 1.f));
}

PersonCasterShader::PersonCasterShader()
{
    compile();
}

void PersonCasterShader::reflectMembers(ShaderVisitor& visitor)
{
    EACP_GPU_FIELDS(visitor, lightViewProjection)
    people.visit(visitor);
}

void PersonCasterShader::define()
{
    auto vertex = people.place(*this);
    auto height = mix(vertex.groundHeight, vertex.position.y(), vertex.shownShare);
    auto position = float3(vertex.position.x(), height, vertex.position.z());

    setPosition(lightViewProjection * float4(position, 1.f));
    setFragment(float4(constant(0.f), 0.f, 0.f, 1.f));
}
} // namespace blendiny::Render
