#pragma once

#include "LightUniforms.h"
#include "ShadowUniforms.h"
#include "SignalShapes.h"

namespace blendiny::Render
{
// Signals are whole up to the first distance, then dissolve until the second, in
// metres from the eye. None is drawn beyond.
inline constexpr auto signalFadeStart = 270.f;
inline constexpr auto signalFadeEnd = 310.f;

inline constexpr auto signalInstanceSlot = 1;

// One vertex of one pole, in the vertex stage.
struct PlacedSignalVertex
{
    PlacedSignalVertex(EACPModels::Blocks::ComposedProgram& program,
                       const eacp::GPU::Float3& eye);

    // World metres.
    eacp::GPU::Float3 position;

    // 1 while the pole is whole, 0 where it is too far away to be drawn.
    eacp::GPU::Float shownShare;

    eacp::GPU::Float footHeight;

    // Of the yaw it is turned by.
    eacp::GPU::Float cosine;
    eacp::GPU::Float sine;

    // Around the vertical, before that yaw.
    eacp::GPU::Float2 mountAxis;

    // SignalVertex::parts, and SignalState's bits.
    eacp::GPU::UInt4 parts;
    eacp::GPU::UInt state;

    eacp::GPU::Float3 turned(const eacp::GPU::Float3& vector) const;

private:
    void place(const eacp::GPU::Float3& point,
               const eacp::GPU::Float3& foot,
               const eacp::GPU::Float4& reachesAndArm);
};

// Writes linear radiance, for a SceneTarget.
struct SignalShader final : EACPModels::Blocks::ComposedProgram
{
    SignalShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;

    // The signalLampOf() that each StreetAxis shows.
    eacp::GPU::Uniform<eacp::GPU::UInt> crosstownLamp;
    eacp::GPU::Uniform<eacp::GPU::UInt> uptownLamp;

    LightUniforms light;
    ShadowUniforms shadow;

private:
    // All sRGB.
    eacp::GPU::Float3 colourOf(std::uint32_t rgb);
    eacp::GPU::Float3 steelColour(const eacp::GPU::UInt& state);
    eacp::GPU::Float3 litLampColour(const eacp::GPU::UInt& lamp);
};

// Depth only, for a ShadowSource. As a pole dissolves, its shadow shortens.
struct SignalCasterShader final : EACPModels::Blocks::ComposedProgram
{
    SignalCasterShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> lightViewProjection;

    // The viewer's, not the sun's.
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
};
} // namespace blendiny::Render
