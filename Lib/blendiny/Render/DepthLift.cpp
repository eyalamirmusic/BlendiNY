#include "DepthLift.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

Float depthScaleOf(const Float& lift, const Float& eyeHeightAbovePlane)
{
    constexpr auto lowestEye = 0.001f;
    constexpr auto largestShare = 0.5f;

    auto share = min(lift / max(eyeHeightAbovePlane, lowestEye), largestShare);
    return 1.f / (1.f - share);
}
} // namespace blendiny::Render
