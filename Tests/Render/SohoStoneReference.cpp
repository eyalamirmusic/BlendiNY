// Ported from parts/street.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SohoStoneReference.h"

#include "GroundNoiseReference.h"

#include <algorithm>
#include <cmath>

namespace SohoStoneReference
{
using namespace GroundNoiseReference;

Stone stoneAt(const Place& place, const Vec3& tint, const Vec3& scan)
{
    auto tapAt = [&](double scale)
    { return noiseAt(place.x * scale, place.z * scale); };

    auto macro = tapAt(0.77);
    auto stain = tapAt(3.54);
    auto speck = tapAt(150.0);
    auto sand = tapAt(64.0);
    auto u = place.fromKerb;

    // The original's bevel lifts v from 0 to 0.03 over the edge of a slab.
    auto v = place.outward.y * 0.03 * (1.0 - line(place.toJoint, 0.0075));
    auto gap = 1.0 - 0.7 * line(place.toJoint, 0.004);

    auto stainMask =
        smooth(0.55, 0.77, stain[0] * 0.4 + macro[1] * 0.5 + 0.10 * speck[0]);
    auto joint = std::max(0.0, v - 0.018 * (speck[2] - 0.5));
    auto crease = std::exp(-std::abs(u - 0.23) * 85.0);
    auto drip = stain[0] * 0.67 + macro[1] * 0.23 + sand[0] * 0.1;
    auto dripwet = 1.0 - smooth(-0.06, 0.092, u - 0.09 * drip);
    auto weather = 1.0 - smooth(0.0, 0.414, std::abs(u - 0.242));
    auto baseShade = 0.637 + 0.363 * smooth(0.0, 0.51, 3.3 - u);
    baseShade *= 1.0 - 0.25 * dripwet - 0.19 * crease - 0.34 * stainMask
                 - 0.141 * weather * (0.27 + drip);
    auto dirt = (weather + 0.52 * dripwet)
                * smooth(0.46, 0.81, 0.56 * drip + 0.3 * sand[1] + 0.14 * speck[0]);
    auto wear = std::abs(u - 1.256 + 0.14 * (macro[1] - 0.5));
    auto gum = smooth(0.85, 0.94, tapAt(29.0)[2] + 0.17 * (speck[0] - 0.5));

    auto worn =
        1.0 - std::min(0.52, dirt * 0.46) - 0.058 * (1.0 - smooth(0.17, 0.68, wear));
    auto factor = (0.761 + 0.373 * macro[0] + 0.136 * stain[2]) * baseShade
                  * (1.0 - 0.6 * smooth(0.90, 0.98, sand[1]))
                  * (0.55 + 0.45 * smooth(0.0, 0.032, joint)) * gap * worn
                  * (1.0 - gum * 0.46);
    auto grit = 0.111 * (speck[0] - 0.5) + 0.044 * (sand[0] - 0.5);

    auto coloured = [&](float slabTint, float channel)
    {
        auto greyed = lerped(scan.y, channel, 0.23);
        return (float) std::max(0.013, slabTint * greyed * factor + grit);
    };

    auto tilt = [&](std::size_t channel)
    {
        return 0.095 * (speck[channel] - 0.5) + 0.046 * (stain[channel] - 0.5)
               + 0.027 * (sand[channel] - 0.5);
    };
    auto x = place.outward.x + tilt(0);
    auto y = place.outward.y + tilt(1);
    auto z = place.outward.z + tilt(2);
    auto length = std::hypot(x, y, z);

    auto roughness = std::clamp(0.79 + 0.085 * (macro[2] - 0.5) - 0.14 * stainMask
                                    - 0.149 * dripwet + 0.062 * weather,
                                0.45,
                                0.9);

    return {
        .colour = {coloured(tint.x, scan.x),
                   coloured(tint.y, scan.y),
                   coloured(tint.z, scan.z)},
        .normal = {(float) (x / length), (float) (y / length), (float) (z / length)},
        .roughness = (float) roughness,
        .stain =
            (float) (1.0 - (1.0 - 0.34 * stainMask) * worn * (1.0 - gum * 0.46))};
}
} // namespace SohoStoneReference
