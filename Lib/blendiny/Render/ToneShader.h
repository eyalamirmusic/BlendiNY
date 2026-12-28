#pragma once

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// From linear radiance to sRGB. Call once in a define().
eacp::GPU::Float3 toneMapped(EACPModels::Blocks::ComposedProgram& program,
                             const eacp::GPU::Float3& radiance);

// Covers the target with the scene, from storedInScene() to sRGB. The target must
// be the scene's size and not an ...UnormSrgb format.
struct ToneShader final : EACPModels::Blocks::ComposedProgram
{
    ToneShader();

    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> scene;

    EACP_SHADER(scene)
};
} // namespace blendiny::Render
