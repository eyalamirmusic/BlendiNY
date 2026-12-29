// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "RoadWearReference.h"

#include "GroundNoiseReference.h"

#include <algorithm>
#include <cmath>

namespace RoadWearReference
{
using namespace GroundNoiseReference;

namespace
{
double toNearest(double at, double spacing)
{
    auto turns = at / spacing;
    return std::abs(turns - std::floor(turns) - 0.5) * spacing;
}
} // namespace

bool hasCutNear(double x, double y)
{
    return texelAt(std::floor(x / 8.56), std::floor(y / 12.82))[0] >= 0.539;
}

Vec3 colourAt(double x, double y, const Road& road)
{
    auto [largeR, largeG, largeB, largeA] = noiseAt(x * 0.119, y * 0.119);
    auto [wearR, wearG, wearB, wearA] = noiseAt(x * 0.578 + 13.0, y * 0.578 + 13.0);
    auto [grainR, grainG, grainB, grainA] = noiseAt(x * 2.17, y * 2.17);
    auto [chipsR, chipsG, chipsB, chipsA] = noiseAt(x * 27.0, y * 27.0);
    auto [gritR, gritG, gritB, gritA] = noiseAt(x * 131.0, y * 131.0);
    auto [districtR, districtG, districtB, districtA] =
        noiseAt(x * 0.0186 + 29.0, y * 0.0186 + 29.0);
    auto [scaleR, scaleG, scaleB, scaleA] =
        noiseAt(x * 8.93 + 0.24 * grainG, y * 8.93 + 0.24 * grainA);

    auto condition = (double) road.wear;
    auto damp = smooth(
        0.56, 0.804, 0.37 * wearB + 0.28 * grainR + 0.28 * largeG + 0.07 * chipsR);
    auto oxidation = std::clamp(
        0.713 * road.age
            + 0.287
                  * smooth(0.24,
                           0.754,
                           0.56 * districtR + 0.32 * districtB + 0.12 * largeR),
        0.0,
        1.0);
    auto mineralAge = 0.42 * scaleA + 0.29 * grainA + 0.19 * wearG + 0.1 * chipsB;
    auto eroded = smooth(0.571, 0.782, mineralAge + 0.172 * (condition - 0.5));

    auto rippleX = 1.64 * (largeB - 0.5) + 0.616 * (wearB - 0.5)
                   + 0.137 * (grainB - 0.5) + 0.039 * (chipsG - 0.5)
                   + 0.013 * (gritR - 0.5);
    auto rippleY = 1.64 * (largeG - 0.5) + 0.616 * (wearR - 0.5)
                   + 0.137 * (grainG - 0.5) + 0.039 * (chipsB - 0.5)
                   + 0.013 * (gritB - 0.5);
    auto toX = toNearest(x + rippleX, 3.58);
    auto toY = toNearest(y + rippleY, 5.71);
    auto crack = line(toX, 0.009) * smooth(0.47, 0.715, wearR)
                 + line(toY, 0.01) * smooth(0.46, 0.72, grainG);
    auto spread = 0.024 + 0.019 * grainA + 0.012 * (chipsR - 0.5);
    auto fillX =
        line(toX, spread) * smooth(0.435, 0.732, 0.53 * largeB + 0.47 * wearR);
    auto fillY = line(toY, spread * 0.68)
                 * smooth(0.532, 0.764, 0.38 * largeB + 0.62 * wearG);
    auto sealed = std::max(fillX, fillY) * (0.541 + 0.48 * grainA);
    auto spall = line(toX - 0.065, 0.057) * smooth(0.58, 0.82, wearR);

    auto oil = damp * smooth(0.47, 0.7, largeB);
    auto stain = smooth(
        0.513, 0.808, 0.37 * wearA + 0.303 * grainB + 0.22 * chipsB + 0.107 * gritG);
    auto dirt = std::clamp(0.56 * oil, 0.0, 1.0);
    auto dust = smooth(0.74, 0.96, gritG) * smooth(0.54, 0.73, grainR);
    auto bond =
        smooth(0.406,
               0.706,
               0.437 * largeA + 0.295 * wearR + 0.177 * grainB + 0.091 * scaleR);
    auto weather = (0.821 + 0.194 * largeA + 0.127 * wearR + 0.084 * bond)
                   * (1.0 - (0.158 + 0.223 * condition) * stain);
    auto age = 1.0
               - (0.653 * std::min(1.0, crack) + 0.214 * spall)
                     * (0.106 + 0.854 * condition);
    auto mineral =
        (gritB - 0.5) * 0.344 + (chipsA - 0.5) * 0.245 + (scaleG - 0.5) * 0.116;
    auto shade = std::max(0.253, 1.029 + mineral) * weather * age;

    auto pock =
        smooth(0.671, 0.855, 0.371 * gritG + 0.334 * chipsB + 0.295 * grainG);
    auto grease = smooth(
        0.631, 0.749, 0.53 * wearA + 0.29 * grainR + 0.13 * chipsR + 0.05 * gritR);
    auto dark =
        smooth(0.524, 0.721, 0.46 * scaleA + 0.31 * grainB + 0.23 * chipsG) * grease;
    auto flint = smooth(0.762, 0.954, gritR + 0.097 * (chipsA - 0.5));
    auto pores = smooth(0.692, 0.869, gritA + 0.132 * (grainB - 0.5));
    auto pits = std::min(
        0.824, 0.375 * pock + 0.134 * grease + 0.299 * dark + 0.401 * pores);

    auto channel = [&](double rock,
                       double fresh,
                       double old,
                       double cool,
                       double warm,
                       double tar,
                       double rust,
                       double dustColour,
                       double flintColour)
    {
        auto tint = rock * lerped(fresh, old, oxidation)
                    * lerped(cool, warm, districtA) * shade;
        tint = lerped(tint, tar * (0.617 + 0.741 * gritR), sealed * 0.812);
        tint *= std::max(0.19, 1.0 - 0.308 * dirt) * lerped(1.0, rust, eroded);
        tint += dustColour * dust;
        tint = tint * (1.0 - pits) + flintColour * 0.836 * flint;
        return (float) (tint * (1.0 + 0.294 * (scaleB - 0.5) * (0.41 + eroded)));
    };

    return {channel(0.2510, 0.248, 0.493, 0.952, 1.093, 0.013, 0.837, 0.068, 0.062),
            channel(0.2340, 0.277, 0.512, 0.982, 1.026, 0.014, 0.779, 0.061, 0.059),
            channel(0.2205, 0.294, 0.521, 1.026, 0.933, 0.016, 0.726, 0.053, 0.055)};
}
} // namespace RoadWearReference
