#pragma once

#include "ColourResponse.h"
#include "ContactShade.h"
#include "SceneSurface.h"
#include "SkyExposure.h"

#include <EACPModelsBlocks/Program/ComposedProgram.h>

namespace blendiny::Render
{
// Shows the scene as the original's camera does. Has the needs of ToneShader and of
// its members.
struct LensShader final : EACPModels::Blocks::ComposedProgram
{
    LensShader();

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> scene;
    SceneSurface surface;
    ContactShade contact;
    SkyExposure sky;
    ColourResponse response;
};
} // namespace blendiny::Render
