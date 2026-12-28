#pragma once

#include "ContactShader.h"

#include <EACPModelsBlocks/Program/PipelinePrograms.h>

#include <optional>

namespace blendiny::Render
{
// Draws the contact shading of a scene into a target of its own, the size of the
// scene. Main thread only.
class ContactPass
{
public:
    // For a ContactShade. Null if it cannot be drawn. Call between passes. The
    // scene needs a sampleable depth, drawn with this camera and no far plane.
    const eacp::GPU::Texture* draw(eacp::GPU::Frame& frame,
                                   const eacp::GPU::Texture& scene,
                                   const EACPModels::SceneCamera& camera);

private:
    std::optional<eacp::GPU::Texture> contacts;
    EACPModels::Blocks::PipelinePrograms<ContactShader> shaders;
};
} // namespace blendiny::Render
