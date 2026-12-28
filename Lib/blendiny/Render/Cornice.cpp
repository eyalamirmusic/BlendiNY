#include "Cornice.h"

#include "WallShader.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

CorniceCoverage corniceCoverage(const BuildingFields& building,
                                const FacadeLayout& layout,
                                const FacadeOpening& opening,
                                const FacadePlace& place,
                                const SunOnWall& sun)
{
    // Metres, from the top of the wall.
    constexpr auto lowest = 0.16f;
    constexpr auto highest = 0.53f;
    constexpr auto beamHeight = 0.244f;
    constexpr auto footlineHeight = 0.076f;

    constexpr auto shareOfStorey = 0.105f;

    constexpr auto brightness = 0.66f;
    constexpr auto beamBrightness = 0.49f;
    constexpr auto footlineBrightness = 0.43f;

    auto height = clamp(layout.upperStorey * shareOfStorey, lowest, highest);
    auto footline = height - footlineHeight;
    auto shadow = clamp(sun.slope * 0.31f, 0.16f, 0.92f);

    // How much of the pixel is above each of these depths, without what is above
    // the wall.
    auto depths =
        float4(min(beamHeight, footline), footline, height, height + shadow);
    auto middle = 0.5f - (layout.rise - place.up) / place.pixelHeight;
    auto above = clamp(depths / place.pixelHeight + middle, 0.f, 1.f)
                 - clamp(middle, 0.f, 1.f);

    auto isDrawn =
        select(hasDressedOpenings(building) && opening.width > 0.f, 1.f, 0.f);

    auto cornice = CorniceCoverage {};
    cornice.whole = above.z() * isDrawn;
    cornice.trim = (above.x() * beamBrightness + above.y() * brightness
                    + (above.z() - above.y()) * footlineBrightness)
                   * isDrawn;
    cornice.shade = (above.w() - above.z()) * (0.16f + 0.43f * sun.facing) * isDrawn;

    return cornice;
}

Float skyAccess(const FacadeOpening& opening,
                const FacadePlace& place,
                const Float& heightAboveSea)
{
    constexpr auto atStreet = 0.76f;
    constexpr auto open = 17.f;
    constexpr auto usualStreet = 9.f;

    auto height = max(place.up, heightAboveSea - usualStreet);

    return select(
        opening.width > 0.f, mix(atStreet, 1.f, smoothstep(0.f, open, height)), 1.f);
}
} // namespace blendiny::Render
