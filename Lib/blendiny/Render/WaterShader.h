#pragma once

#include "LightUniforms.h"
#include "Mesh.h"
#include "ShadowUniforms.h"

#include <EACPModelsBlocks/Water/WindWaves.h>

namespace blendiny::Render
{
enum class WaterKind
{
    River,

    // The red of its vertices is the share of tannin, which browns the water.
    Pond
};

// Writes linear radiance, for a SceneTarget. The surface stays flat: the waves
// only turn its normals, and they depend on world position and time alone.
struct WaterShader final : EACPModels::Blocks::ComposedProgram
{
    explicit WaterShader(WaterKind kindToDraw);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;
    eacp::GPU::Uniform<eacp::GPU::Float3> eye;
    EACPModels::Blocks::WindWaveUniforms swell;
    EACPModels::Blocks::WindWaveUniforms chop;
    LightUniforms light;
    ShadowUniforms shadow;

private:
    EACPModels::Blocks::WindWaveSample wavesAt(const eacp::GPU::Float2& place) const;
    eacp::GPU::Float3 constantColour(const Vec3& linear);
    eacp::GPU::Float3 reflectionTowards(const eacp::GPU::Float3& unitRay);
    eacp::GPU::Float3 bodyRadiance(const eacp::GPU::Float3& normal,
                                   const eacp::GPU::Float& sunVisibility);
    eacp::GPU::Float3 pondReflectionTowards(const eacp::GPU::Float3& unitRay);
    eacp::GPU::Float3 pondBodyRadiance(const eacp::GPU::Float2& place,
                                       const eacp::GPU::Float& tannin,
                                       const eacp::GPU::Float& sunVisibility);
    eacp::GPU::Float3 sunGlint(const eacp::GPU::Float3& normal,
                               const eacp::GPU::Float3& towardsEye,
                               const eacp::GPU::Float& lostVariance);

    WaterKind kind;
};
} // namespace blendiny::Render
