#include "ContactPass.h"

#include "CoveringPrograms.h"

#include <EACPModelsBlocks/Textures/TargetSizes.h>

namespace blendiny::Render
{
const eacp::GPU::Texture* ContactPass::draw(eacp::GPU::Frame& frame,
                                            const eacp::GPU::Texture& scene,
                                            const EACPModels::SceneCamera& camera)
{
    constexpr auto format = eacp::GPU::TextureFormat::RGBA16Float;
    const auto width = scene.width();
    const auto height = scene.height();

    if (!EACPModels::Blocks::hasSize(contacts, width, height))
        contacts = eacp::GPU::Device::shared().makeTexture({.width = width,
                                                            .height = height,
                                                            .format = format,
                                                            .renderTarget = true},
                                                           nullptr);

    if (!contacts->isValid() || !prepareToCover(shaders, format))
        return nullptr;

    auto pass = frame.beginPass(*contacts);
    shaders->scene = scene;
    shaders->surface.set(scene, camera);
    pass.draw(*shaders);

    return &*contacts;
}
} // namespace blendiny::Render
