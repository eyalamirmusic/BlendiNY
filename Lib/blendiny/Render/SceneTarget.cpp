#include "SceneTarget.h"

#include "CoveringPrograms.h"
#include "SceneRadiance.h"

#include <EACPModelsBlocks/Textures/TargetSizes.h>

#include <utility>

namespace blendiny::Render
{
namespace
{
constexpr auto farthestDepth = 0.f;
} // namespace

SceneTarget::SceneTarget(int sampleCountToUse,
                         Lens lensToUse,
                         MakeTexture makeTextureToUse)
    : samples(sampleCountToUse)
    , lens(lensToUse)
    , makeTexture(std::move(makeTextureToUse))
{
}

eacp::GPU::Texture
    SceneTarget::makeTextureOnDevice(const eacp::GPU::TextureDescriptor& descriptor)
{
    return eacp::GPU::Device::shared().makeTexture(descriptor, nullptr);
}

void SceneTarget::fitTo(const eacp::GPU::Frame& frame)
{
    const auto pixels = frame.pixelSize();
    const auto width = (int) pixels.x;
    const auto height = (int) pixels.y;

    if (EACPModels::Blocks::hasSize(scene, width, height))
        return;

    auto descriptor = eacp::GPU::TextureDescriptor {
        .width = width,
        .height = height,
        .format = format,
        .renderTarget = true,
        .depth = true,
        .sampleableDepth = lens == Lens::on,
        .clearDepth = farthestDepth,
        .sampleCount = samples,
    };

    scene = makeTexture(descriptor);

    if (lens == Lens::off || sceneWithDepth() != nullptr)
        return;

    descriptor.sampleableDepth = false;
    scene = makeTexture(descriptor);

    // Only if the depth was to blame, so that it is not tried at every size.
    if (scene->isValid())
        lens = Lens::off;
}

const eacp::GPU::Texture* SceneTarget::sceneWithDepth() const
{
    const auto hasDepth =
        scene.has_value() && scene->isValid() && scene->hasSampleableDepth();

    return hasDepth ? &*scene : nullptr;
}

eacp::GPU::RenderPass SceneTarget::beginPass(eacp::GPU::Frame& frame,
                                             const eacp::Maths::Vec3& background)
{
    using eacp::GPU::DepthAction;

    fitTo(frame);

    const auto stored = storedInScene(background);
    const auto keepsDepth = sceneWithDepth() != nullptr;

    return frame.beginPass(
        *scene,
        {.clearColor = {stored.x, stored.y, stored.z, 1.f},
         .clearDepth = farthestDepth,
         .depthAction = keepsDepth ? DepthAction::Keep : DepthAction::Clear});
}

void SceneTarget::present(eacp::GPU::Frame& frame)
{
    const auto isReady = prepareToCover(toneShaders, frame.drawableFormat());
    auto pass = frame.beginPass();

    if (!isReady || !scene.has_value() || !scene->isValid())
        return;

    toneShaders->scene = *scene;
    pass.draw(*toneShaders);
}

void SceneTarget::present(eacp::GPU::Frame& frame,
                          const EACPModels::SceneCamera& camera,
                          const Light& light,
                          const ShownBakedLight& bakedLight)
{
    const auto* readable = sceneWithDepth();
    const auto* contacts =
        readable != nullptr ? contactPass.draw(frame, *readable, camera) : nullptr;

    if (contacts == nullptr || !prepareToCover(lensShaders, frame.drawableFormat()))
    {
        present(frame);
        return;
    }

    auto pass = frame.beginPass();
    lensShaders->scene = *readable;
    lensShaders->surface.set(*readable, camera);
    lensShaders->contact.set(*contacts);
    lensShaders->sky.set(bakedLight, camera, light);
    lensShaders->response.set(light, camera);
    pass.draw(*lensShaders);
}
} // namespace blendiny::Render
