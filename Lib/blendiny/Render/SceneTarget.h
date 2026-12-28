#pragma once

#include "ContactPass.h"
#include "LensShader.h"
#include "ToneShader.h"

#include <EACPModelsBlocks/Program/PipelinePrograms.h>

#include <eacp/Core/Maths/Maths.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace blendiny::Render
{
enum class Lens : std::uint8_t
{
    off,

    // Shows the scene through LensShader, for which it keeps the scene's depth.
    on
};

// What the city is drawn into: radiance as from storedInScene() with reversed
// depth, the size of the frame. Main thread only.
class SceneTarget
{
public:
    static constexpr auto format = eacp::GPU::TextureFormat::RGBA16Float;

    using MakeTexture =
        std::function<eacp::GPU::Texture(const eacp::GPU::TextureDescriptor&)>;

    // Antialiasing happens here, so the view itself needs setSampleCount(1) and
    // no depth.
    explicit SceneTarget(int sampleCountToUse,
                         Lens lensToUse = Lens::off,
                         MakeTexture makeTextureToUse = makeTextureOnDevice);

    // Call before the first pass.
    void turnLensOff() { lens = Lens::off; }

    // `background` is linear radiance.
    eacp::GPU::RenderPass beginPass(eacp::GPU::Frame& frame,
                                    const eacp::Maths::Vec3& background);

    // Tone maps into a pass of its own over the whole frame. Call after the pass
    // from beginPass() has ended, in the same frame.
    void present(eacp::GPU::Frame& frame);

    // The same through the lens, where the depth can be read. The scene must have
    // been drawn with this camera, no far plane and this light.
    void present(eacp::GPU::Frame& frame,
                 const EACPModels::SceneCamera& camera,
                 const Light& light,
                 const ShownBakedLight& bakedLight = {});

    // After the pass, the scene with its depth for a SceneSurface. Null with the
    // lens off, and on a device that cannot read the depth of this many samples.
    const eacp::GPU::Texture* sceneWithDepth() const;

    int sampleCount() const { return samples; }

private:
    static eacp::GPU::Texture
        makeTextureOnDevice(const eacp::GPU::TextureDescriptor& descriptor);

    void fitTo(const eacp::GPU::Frame& frame);

    int samples;
    Lens lens;
    MakeTexture makeTexture;
    std::optional<eacp::GPU::Texture> scene;
    ContactPass contactPass;
    EACPModels::Blocks::PipelinePrograms<ToneShader> toneShaders;
    EACPModels::Blocks::PipelinePrograms<LensShader> lensShaders;
};
} // namespace blendiny::Render
