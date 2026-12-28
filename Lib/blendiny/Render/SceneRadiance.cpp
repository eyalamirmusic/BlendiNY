#include "SceneRadiance.h"

#include <EACPModels/Lighting/LumaWeightedResolve.h>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
Float exposedLuma(const Float3& radiance)
{
    auto luma =
        0.2126f * radiance.x() + 0.7152f * radiance.y() + 0.0722f * radiance.z();

    return sceneExposure * max(luma, 0.f);
}
} // namespace

// The first and last are EACPModels::Blocks::Shading::compressForResolve and
// expandAfterResolve, which take the exposure only as a shader value.
Float3 storedInScene(const Float3& radiance)
{
    return radiance / (1.f + exposedLuma(radiance));
}

eacp::Maths::Vec3 storedInScene(const eacp::Maths::Vec3& radiance)
{
    return EACPModels::compressForResolve(radiance, sceneExposure);
}

Float3 radianceFromScene(const Float3& stored)
{
    constexpr auto smallestDivisor = 1e-3f;

    return stored / max(1.f - exposedLuma(stored), smallestDivisor);
}
} // namespace blendiny::Render
