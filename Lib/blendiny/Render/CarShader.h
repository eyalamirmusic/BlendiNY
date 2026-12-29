#pragma once

#include "CarInstance.h"
#include "CarShapes.h"
#include "LightUniforms.h"
#include "ShadowUniforms.h"

namespace blendiny::Render
{
// CarVertex as the shader sees it.
struct CarVertexFields
{
    eacp::GPU::Float x;
    eacp::GPU::Float y;
    eacp::GPU::Float z;
    eacp::GPU::UInt normal;
    eacp::GPU::UInt colour;
    eacp::GPU::UInt part;
    eacp::GPU::Float axleX;
    eacp::GPU::Float axleY;
    eacp::GPU::Float axleZ;

    EACP_SHADER_STRUCT(
        CarVertexFields, x, y, z, normal, colour, part, axleX, axleY, axleZ)
};

// One vertex of one car, in the vertex stage.
struct PlacedCarVertex
{
    // World metres.
    eacp::GPU::Float3 position;
    eacp::GPU::Float3 unitNormal;

    // Of the road below the middle of the car.
    eacp::GPU::Float roadHeight;

    // sRGB.
    eacp::GPU::Float3 colour;

    // A CarPart.
    eacp::GPU::UInt part;

    // CarState's bits.
    eacp::GPU::UInt state;

    // 1 while the car is whole, 0 where it is too far away to be drawn.
    eacp::GPU::Float shownShare;

    // The share of its pixels that show the detailed body instead of the plain one.
    eacp::GPU::Float detailedShare;

    // CarGlassPoint's, of the windows of detailed bodies only.
    eacp::GPU::Float glassTint;
    eacp::GPU::Float2 onPane;
};

// Cars are whole up to the first distance, then dissolve until the second, in
// metres from the eye. None is drawn beyond.
inline constexpr auto carFadeStart = 269.f;
inline constexpr auto carFadeEnd = 310.f;

// Cars have the detailed body up to the first distance and the plain one from the
// second. In between, each pixel shows one of them.
inline constexpr auto carDetailStart = 65.f;
inline constexpr auto carDetailEnd = 68.f;

enum class CarBodyKind
{
    // CarShapes.
    Plain,

    // CarDetailShapes.
    Detailed
};

// Slot 0 stays empty: eacp keeps it for vertices, and these come from a storage
// buffer.
inline constexpr auto carInstanceSlot = 1;

// The cars' geometry as a member of a ComposedProgram: visit it from
// reflectMembers(), bind the vertices of the shapes to vertices.slot, and call
// place() from define(). A car drawn once with each body shows only one of them.
struct CarShapeUniforms
{
    void visit(eacp::GPU::ShaderVisitor& visitor);

    void setBody(CarBodyKind kind, int shapeVerticesPerShell);

    PlacedCarVertex place(EACPModels::Blocks::ComposedProgram& program,
                          const eacp::GPU::UInt& vertexId) const;

    eacp::GPU::Uniform<eacp::GPU::StructInputBuffer<CarVertexFields>> vertices;
    eacp::GPU::Uniform<eacp::GPU::UInt> verticesPerShell;

    // A CarBodyKind.
    eacp::GPU::Uniform<eacp::GPU::UInt> bodyKind;

    // The viewer's, in a shadow pass too.
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
};

// Writes linear radiance, for a SceneTarget.
struct CarShader final : EACPModels::Blocks::ComposedProgram
{
    CarShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    CarShapeUniforms shapes;
    LightUniforms light;
    ShadowUniforms shadow;

private:
    // Of the street and the sky, in the varnish and the glass. Without it, the
    // shaded side of a dark car is black.
    eacp::GPU::Float3 reflectionOn(const eacp::GPU::UInt& part,
                                   const eacp::GPU::Float3& albedo,
                                   const eacp::GPU::Float3& unitNormal,
                                   const eacp::GPU::Float3& position) const;
    eacp::GPU::Float3 lampRadianceOf(const eacp::GPU::UInt& part,
                                     const eacp::GPU::UInt& state);
    eacp::GPU::Float3 constantColour(const Vec3& linear);
};

// Depth only, for a ShadowSource. As a car dissolves, its shadow shortens. Only the
// body that most of the car's pixels show casts one.
struct CarCasterShader final : EACPModels::Blocks::ComposedProgram
{
    CarCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;
    CarShapeUniforms shapes;
};
} // namespace blendiny::Render
