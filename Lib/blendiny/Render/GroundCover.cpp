#include "GroundCover.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
namespace
{
constexpr auto largestCode = 255.f;

Color withCode(const Color& srgb, float code)
{
    return {srgb.r, srgb.g, srgb.b, code / largestCode};
}
} // namespace

Color covered(const Color& srgb, GroundCover cover)
{
    return withCode(srgb, (float) cover);
}

Color gutterAt(const Color& srgb, float metresFromKerb)
{
    auto share = std::clamp(metresFromKerb / gutterWidth, 0.f, 1.f);

    return withCode(srgb,
                    std::lerp((float) GroundCover::GutterAtKerb,
                              (float) GroundCover::GutterAtFarSide,
                              share));
}
} // namespace blendiny::Render
