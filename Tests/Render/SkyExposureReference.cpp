#include "SkyExposureReference.h"

#include "ColourResponseReference.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace RenderTests
{
using blendiny::Render::BakedMapLevels;

namespace SkyExposureReference
{
constexpr auto white = Vec3 {1.f, 1.f, 1.f};

float smooth(float from, float to, float value)
{
    const auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Bilinear, at a place given as a share of the whole map.
float texelAt(
    const BakedMapLevels& map, int level, double u, double v, int channel = 0)
{
    const auto columns = std::max(1, map.grid.columns >> level);
    const auto rows = std::max(1, map.grid.rows >> level);
    const auto x = u * columns - 0.5;
    const auto y = v * rows - 0.5;
    const auto left = (int) std::floor(x);
    const auto top = (int) std::floor(y);

    auto at = [&](int column, int row)
    {
        const auto index = std::clamp(row, 0, rows - 1) * columns
                           + std::clamp(column, 0, columns - 1);
        const auto byte = index * map.grid.bytesPerTexel() + channel;
        return map.chain.levels[level][byte] / 255.0;
    };

    return (float) std::lerp(
        std::lerp(at(left, top), at(left + 1, top), x - left),
        std::lerp(at(left, top + 1), at(left + 1, top + 1), x - left),
        y - top);
}

float roofHeightAt(const BakedMapLevels& map, double x, double z, float mipLevel)
{
    const auto extent = map.grid.extent();
    const auto u = (x - map.grid.origin.x) / extent.x;
    const auto v = (z - map.grid.origin.z) / extent.z;
    const auto level = (int) mipLevel;
    const auto root = std::lerp(texelAt(map, level, u, v),
                                texelAt(map, level + 1, u, v),
                                mipLevel - (float) level);

    return 600.f * root * root;
}

struct Step
{
    float metres = 0.f;
    float mipLevel = 0.f;
};

constexpr Step steps[] = {
    {6.f, 0.18f}, {15.f, 0.73f}, {31.f, 1.29f}, {59.f, 1.99f}, {107.f, 2.61f}};
} // namespace SkyExposureReference

ExpectedEnclosure expectedEnclosure(const BakedMapLevels& roofs,
                                    const Vec3& position,
                                    const Vec3& normal)
{
    using namespace SkyExposureReference;

    const auto height = position.y + 1.35f;
    auto blocked = 0.f;
    auto sides = 0.f;
    auto sun = 0.f;
    auto open = 0.f;
    auto den = 0.f;

    for (auto side = 0; side < 8; ++side)
    {
        const auto angle =
            std::atan2(0.36236, 0.93185) + side * std::numbers::pi / 4.0;
        const auto x = std::cos(angle);
        const auto z = std::sin(angle);
        auto s = 0.f;

        for (const auto& step: steps)
        {
            const auto roof =
                roofHeightAt(roofs,
                             position.x + 1.27 * normal.x + x * step.metres,
                             position.z + 1.27 * normal.z + z * step.metres,
                             step.mipLevel);
            const auto slope = (roof - height) / step.metres;
            s = std::max(s, slope);

            if (&step == &steps[0])
                open += smooth(0.12f, 1.1f, slope);
        }

        const auto facing = (float) (x * normal.x + z * normal.z);
        const auto w = 0.08f + std::max(0.f, facing + 0.7f * normal.y);
        const auto lat = s / std::sqrt(1.f + s * s);
        const auto wall = lat * (1.27f - 0.27f * lat);

        blocked += w * s * s / (1.f + s * s);
        sides += w * wall;
        sun += w * (1.f - wall) * (float) (x * -0.395 + z * 0.84);
        den += w;
    }

    den = std::max(den, 0.1f);
    return {blocked / den, sides / den, sun / den, smooth(5.9f, 7.99f, open)};
}

Vec3 expectedBouncedLight(const BakedMapLevels& map,
                          const Vec3& position,
                          const Vec3& normal)
{
    using namespace SkyExposureReference;

    const auto extent = map.grid.extent();
    const auto u =
        ((double) position.x + 2.85 * normal.x - map.grid.origin.x) / extent.x;
    const auto v =
        ((double) position.z + 2.85 * normal.z - map.grid.origin.z) / extent.z;

    if (u < 0.001 || v < 0.001 || u > 0.332 || v > 0.999)
        return {};

    auto texel = [&](int slice, int channel)
    { return texelAt(map, 0, u + slice / 3.0, v, channel); };

    const auto h = position.y - 100.f * texel(1, 3);
    const auto leg = smooth(3.1f, 18.f, h);
    const auto up = smooth(18.f, 51.f, h);

    auto in = [&](int channel)
    {
        return std::lerp(std::lerp(texel(0, channel), texel(1, channel), leg),
                         texel(2, channel),
                         up);
    };

    const auto warmth =
        std::clamp(std::lerp(texel(0, 3) / std::max(texel(0, 0), 0.012f),
                             texel(2, 3) / std::max(texel(2, 0), 0.012f),
                             up),
                   0.f,
                   1.f);
    const auto r = in(0);
    const auto lit =
        r * (0.72f + 0.23f * normal.y)
        + 0.68f * ((2.f * in(1) - r) * normal.x + (2.f * in(2) - r) * normal.z);

    return lerp(Vec3 {1.12f, 0.968f, 0.82f}, Vec3 {1.58f, 0.83f, 0.47f}, warmth)
           * (std::max(0.f, lit) * map.grid.scale * (1.f - smooth(51.f, 118.f, h))
              * smooth(-2.6f, 0.15f, h));
}

Vec3 expectedLightWithin(const ExpectedEnclosure& enclosure,
                         const LitSurface& surface,
                         const Vec3& bounced,
                         float aloft)
{
    using namespace SkyExposureReference;

    const auto& rgb = surface.radiance;
    const auto z = surface.depth;
    const auto up = surface.normalHeight;
    const auto occ = enclosure.hiddenSky;
    const auto interior = enclosure.indoors;
    const auto y = luminanceOf(rgb);
    const auto shade = 1.f - smooth(0.1f, 0.84f, y);
    const auto control =
        0.64f * (1.f - smooth(160.f, 500.f, z)) * (1.f - 0.84f * interior);
    const auto day = smooth(0.95f, 2.7f, z) * (1.f - smooth(170.f, 380.f, z));

    auto c = rgb
                 * (white
                    - Vec3 {0.435f, 0.52f, 0.64f}
                          * (control * occ * (0.224f + 0.65f * shade)))
             + Vec3 {1.51f, 1.08f, 0.8f} * (0.002f * occ * control);

    const auto fill =
        day * shade * smooth(0.023f, 0.145f, y) * (1.f - 0.76f * interior);
    c = c
        * (white
           - (lerp(Vec3 {0.088f, 0.018f, -0.045f},
                   Vec3 {0.095f, 0.137f, 0.187f},
                   smooth(0.05f, 0.89f, -up))
              + white * (0.143f * occ))
                 * fill);
    c = c
        + min(rgb, white * 0.56f) * bounced
              * ((0.67f + 4.84f * shade) * (1.f - smooth(142.f, 330.f, z))
                 * (1.f - interior) * (1.f - 0.19f * fill));

    const auto e = day * (1.f - smooth(36.f, 118.f, z)) * (1.f - aloft);
    const auto weight =
        e * smooth(0.008f, 0.066f, e) * surface.flatness * (1.f - 0.73f * interior);
    const auto lateral = 1.f - std::abs(up);
    const auto sky = std::lerp(occ, enclosure.hiddenSkyline, lateral);
    const auto close = std::clamp(0.5f + 0.75f * enclosure.openingToSun, 0.f, 1.f);
    const auto block = sky * (0.197f + 0.294f * lateral)
                       * (1.f - smooth(0.16f, 0.82f, y))
                       * (0.4f + 0.6f * smooth(0.007f, 0.061f, y));

    c = c
        * (white
           + (Vec3 {0.119f, 0.141f, 0.163f} * ((1.f - sky) * std::max(0.f, up))
              + Vec3 {0.06f, 0.07f, 0.086f} * (lateral * (1.f - sky))
              + Vec3 {0.06f, 0.01f, -0.05f} * std::max(0.f, -up)
              - Vec3 {0.95f, 1.f, 1.08f} * block)
                 * weight);

    const auto chroma =
        min(max(rgb / std::max(y, 0.011f), white * 0.027f), white * 2.36f);

    return c
           + lerp(Vec3 {0.965f, 0.985f, 1.04f}, Vec3 {1.14f, 1.f, 0.897f}, close)
                 * lerp(white, chroma, 0.82f)
                 * (weight * smooth(0.002f, 0.042f, y)
                    * (1.f - smooth(0.22f, 0.65f, y)) * (0.026f + 0.012f * close)
                    * sky * (0.47f + 0.32f * lateral));
}
} // namespace RenderTests
