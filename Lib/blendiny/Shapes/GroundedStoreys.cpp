#include "GroundedStoreys.h"

#include <algorithm>

namespace blendiny::Shapes
{
GroundedStoreys::GroundedStoreys(float base,
                                 float height,
                                 float groundStoreyHeight,
                                 int numStoreys)
    : floorY(base)
    , rise(height)
    , firstStorey(std::min(groundStoreyHeight, height))
    , floors(numStoreys)
{
}

void GroundedStoreys::startAtKerb(float kerb)
{
    constexpr auto leastRise = 0.75f;
    constexpr auto lowestUpperStorey = 2.55f;
    constexpr auto highestUpperStorey = 4.92f;
    constexpr auto lowestFirstStorey = 2.68f;
    constexpr auto highestFirstStorey = 6.15f;
    constexpr auto mostAboveUpperStorey = 2.7f;
    constexpr auto lowestOnlyStorey = 2.6f;

    auto base = floorY;
    auto top = base + rise;
    auto upperStorey =
        std::clamp((rise - firstStorey) / (float) std::max(1, floors - 1),
                   lowestUpperStorey,
                   highestUpperStorey);

    floorY = std::min(kerb, top - leastRise);
    rise = top - floorY;
    firstStorey += base - floorY;

    while (firstStorey < lowestFirstStorey && floors > 1)
    {
        --floors;
        firstStorey += upperStorey;
    }

    while (firstStorey > highestFirstStorey
           && firstStorey > upperStorey + mostAboveUpperStorey)
    {
        ++floors;
        firstStorey -= upperStorey;
    }

    firstStorey = std::clamp(firstStorey, std::min(lowestOnlyStorey, rise), rise);
}
} // namespace blendiny::Shapes
