#pragma once

#include <EACPModelsBlocks/Program/FullscreenTriangle.h>
#include <EACPModelsBlocks/Program/PipelinePrograms.h>

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// Readies a shader that covers its whole target. False if it cannot be drawn.
template <typename Shader>
bool prepareToCover(EACPModels::Blocks::PipelinePrograms<Shader>& shaders,
                    eacp::GPU::TextureFormat target)
{
    auto pipeline = eacp::GPU::RenderPipelineDescriptor {};
    pipeline.colorFormat = eacp::GPU::pixelFormatFor(target);

    return shaders.prepare(
        pipeline,
        [](Shader& shader)
        { shader.setVertices(EACPModels::Blocks::fullscreenCorners); });
}
} // namespace blendiny::Render
