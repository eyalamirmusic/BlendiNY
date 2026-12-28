#pragma once

#include "LightUniforms.h"
#include "PersonBody.h"
#include "PersonInstance.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
// PersonBone as the shader sees it.
struct PersonBoneFields
{
    eacp::GPU::Float4 x;
    eacp::GPU::Float4 y;
    eacp::GPU::Float4 z;

    EACP_SHADER_STRUCT(PersonBoneFields, x, y, z)
};

inline constexpr auto personInstanceSlot = 1;

// One vertex of one person, in the vertex stage.
struct PlacedPersonVertex
{
    // World metres.
    eacp::GPU::Float3 position;
    eacp::GPU::Float3 normal;

    // Below the person.
    eacp::GPU::Float groundHeight;

    // As PersonInstance::shownShare.
    eacp::GPU::Float shownShare;

    // Into PackedPeople::colours.
    eacp::GPU::UInt colourIndex;
};

// The people's bones as a member of a ComposedProgram: visit it from
// reflectMembers(), bind PackedPeople::bones to bones.slot, and call place() from
// define().
struct PersonBonesUniforms
{
    void visit(eacp::GPU::ShaderVisitor& visitor);

    PlacedPersonVertex place(EACPModels::Blocks::ComposedProgram& program) const;

    eacp::GPU::Uniform<eacp::GPU::StructInputBuffer<PersonBoneFields>> bones;
};

// Writes linear radiance, for a SceneTarget.
struct PersonShader final : EACPModels::Blocks::ComposedProgram
{
    PersonShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    PersonBonesUniforms people;

    // PackedPeople::colours.
    eacp::GPU::Uniform<eacp::GPU::UIntInputBuffer> colours;

    LightUniforms light;
    ShadowUniforms shadow;
};

// Depth only, for a ShadowSource. As a person dissolves, their shadow shortens.
struct PersonCasterShader final : EACPModels::Blocks::ComposedProgram
{
    PersonCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;
    PersonBonesUniforms people;
};
} // namespace blendiny::Render
