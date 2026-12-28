#include "ColourResponseReference.h"

#include <algorithm>
#include <cmath>

namespace RenderTests
{
using blendiny::Render::Light;

namespace ColourResponseReference
{
constexpr auto white = Vec3 {1.f, 1.f, 1.f};

float smooth(float from, float to, float value)
{
    const auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

float streetShare(float z)
{
    return smooth(0.95f, 2.7f, z) * (1.f - smooth(170.f, 380.f, z));
}

float excessGreen(const Vec3& c)
{
    return c.y - std::max(c.x, c.z);
}

Vec3 localContrast(const Vec3& c, float meter)
{
    const auto y = luminanceOf(c);
    const auto shade = 1.f - smooth(0.074f, 0.52f, y);
    const auto middle = smooth(0.014f, 0.086f, y) * (1.f - smooth(0.48f, 1.29f, y));
    const auto green = std::clamp(excessGreen(c) / (0.07f + y), 0.f, 0.27f);
    const auto own = y / (y + 0.205f);
    const auto tint =
        lerp(Vec3 {1.028f, 1.005f, 0.97f}, Vec3 {0.975f, 1.007f, 1.055f}, shade);

    auto r =
        lerp(white * y, c, 0.928f) * tint + Vec3 {0.004f, 0.006f, 0.009f} * shade;
    r *= 1.015f + 0.061f * middle + 0.068f * shade
         + std::clamp(0.49f * (0.438f - meter), -0.082f, 0.164f)
         + std::clamp(0.29f * (own - meter), -0.114f, 0.095f);
    r.x += 0.095f * y * green;
    return r;
}

Vec3 airAndBalance(Vec3 c, const SeenPixel& pixel, const Light& light)
{
    const auto z = pixel.depth;
    const auto mu = std::max(dot(pixel.ray, light.towardsSun), 0.f);
    const auto air = (1.f - 0.67f * light.aloft) * (1.f - smooth(1700.f, 3750.f, z))
                     * smooth(8.f, 28.f, z) * z / (z + 288.f);
    const auto ambient = lerp(light.fogColour * 1.49f,
                              light.horizon + Vec3 {0.154f, 0.145f, 0.143f},
                              std::pow(mu, 3.f));
    c = lerp(c,
             ambient,
             (0.047f + 0.061f * std::pow(mu, 4.f)) * air
                 * (1.f - smooth(0.11f, 0.68f, pixel.ray.y)));

    const auto y = std::max(luminanceOf(c), 0.f);
    const auto street = streetShare(z);
    const auto warm = std::clamp((c.x - c.z) / (0.056f + y), 0.f, 1.f);
    const auto leaf = std::clamp(excessGreen(c) / (0.041f + y), 0.f, 0.38f);
    const auto energy =
        smooth(0.046f + 0.028f * street, 0.387f + 0.103f * street, y);
    const auto shade = 1.f - smooth(0.007f, 0.129f, y);
    const auto balance =
        lerp(Vec3 {0.895f, 1.f, 1.065f}, Vec3 {1.062f, 1.002f, 0.916f}, energy);

    c = c
        * lerp(white,
               balance,
               (1.f - 0.84f * smooth(0.68f, 2.32f, y)) * (1.f - 0.32f * warm));
    c.x += 0.386f * leaf * y;
    c.y -= 0.141f * leaf * y;
    c = lerp(white * luminanceOf(c), c, 1.081f - 0.131f * warm - 0.199f * leaf);

    const auto density = 0.825f + 0.270f * (1.f - shade) + 0.063f * energy;
    c *= std::lerp(density, 0.966f, smooth(0.59f, 1.56f, y))
         + std::clamp(0.151f * (0.57f - pixel.nearbyBrightness), -0.072f, 0.092f);

    const auto x = std::max(0.f, y - 0.81f);
    c *= 1.f - 0.77f * street * x * x / ((x + 0.78f) * (x + 1.42f));

    return c + Vec3 {0.0007f, 0.001f, 0.0016f} * shade + pixel.glow * 0.0011f;
}

Vec3 streetAir(const Vec3& c, const SeenPixel& pixel, const Light& light)
{
    const auto z = pixel.depth;
    const auto y = std::max(luminanceOf(c), 0.f);
    const auto front =
        std::pow(std::max(dot(pixel.ray, light.towardsSun), 0.f), 4.f);
    const auto up = pixel.normal.y;
    const auto flat = pixel.flatness;
    const auto shade = 1.f - smooth(0.037f, 0.24f, y);
    const auto border = 1.f - smooth(0.32f, 0.98f, y);
    const auto black = smooth(0.006f, 0.049f, y);
    const auto body =
        flat * smooth(0.52f, 0.9f, up) * black * (1.f - shade) * border;

    const auto hue = min(max(c / std::max(y, 0.01f), white * 0.03f), white * 2.22f);
    auto local = c
                 * (Vec3 {0.974f, 0.968f, 0.98f} - Vec3 {0.21f, 0.19f, 0.18f} * body
                    + Vec3 {0.061f, 0.032f, -0.004f} * (0.76f * flat + 0.24f) * shade
                          * border);
    local += Vec3 {0.92f, 0.947f, 1.03f} * (0.013f * shade + 0.011f * front)
             * (0.32f + 0.28f * flat * (1.f - std::abs(up)) * shade) * border * black
             * lerp(white, hue, 0.74f);
    local -= min(c * 0.28f, Vec3 {0.0025f, 0.0028f, 0.0034f} * shade);

    const auto air =
        lerp(Vec3 {0.433f, 0.592f, 0.717f}, Vec3 {0.848f, 0.811f, 0.753f}, front);
    const auto scattering = (1.f - smooth(0.19f, 0.64f, pixel.ray.y))
                            * smooth(7.f, 56.f, z) * z / (z + 210.f)
                            * (0.022f + 0.052f * front)
                            * (1.f - 0.74f * smooth(0.125f, 0.62f, y));
    const auto path = (1.f - light.aloft) * smooth(0.96f, 2.84f, z)
                      * (1.f - smooth(232.f, 620.f, z));

    return lerp(c, lerp(local, air, scattering), path);
}

Vec3 film(const Vec3& c, float own, const SeenPixel& pixel, const Light& light)
{
    const auto z = pixel.depth;
    const auto front =
        std::pow(std::max(dot(pixel.ray, light.towardsSun), 0.f), 4.f);
    const auto positive = max(c, Vec3 {});
    const auto y = luminanceOf(positive);
    const auto shade = 1.f - smooth(0.026f, 0.29f, y);
    const auto reflected = std::clamp(pixel.nearbyBrightness - own, 0.f, 0.6f);
    const auto distant = smooth(9.f, 55.f, z) * z / (z + 215.f)
                         * (1.f - smooth(0.29f, 0.9f, pixel.ray.y));

    auto g = positive
             * lerp(Vec3 {1.112f, 1.041f, 0.983f},
                    Vec3 {1.088f, 1.041f, 1.008f},
                    smooth(0.087f, 0.605f, y));
    g += (Vec3 {0.0022f, 0.0017f, 0.0018f}
          + Vec3 {0.014f, 0.012f, 0.011f} * reflected)
         * shade;
    g += pixel.glow * (0.00094f * (0.62f + 0.38f * shade));
    g = lerp(
        g,
        lerp(Vec3 {0.413f, 0.503f, 0.649f}, Vec3 {0.846f, 0.712f, 0.544f}, front),
        distant * (0.030f + 0.041f * front) * std::lerp(1.f, 0.71f, light.aloft));
    g = lerp(white * luminanceOf(g), g, 0.981f - 0.036f * shade - 0.051f * distant);

    return lerp(c,
                g,
                (1.f - 0.61f * light.aloft) * smooth(1.13f, 3.58f, z)
                    * (1.f - smooth(2120.f, 5580.f, z)));
}

Vec3 withHalo(const SeenPixel& pixel, const Light& light)
{
    const auto z = pixel.depth;
    const auto open = smooth(6.f, 39.f, z) * (1.f - smooth(890.f, 3870.f, z));

    return pixel.radiance * (1.f - 0.329f * light.aloft * open)
           + pixel.glow * (0.0048f - 0.00154f * streetShare(z));
}
} // namespace ColourResponseReference

float luminanceOf(const Vec3& colour)
{
    return dot(colour, Vec3 {0.2126f, 0.7152f, 0.0722f});
}

float uniformBrightness(const Vec3& radiance)
{
    const auto y = luminanceOf(radiance);
    return y / (y + 0.205f);
}

Vec3 expectedLocalContrast(const SeenPixel& pixel, const Light& light)
{
    using namespace ColourResponseReference;

    return localContrast(withHalo(pixel, light), pixel.nearbyBrightness);
}

Vec3 expectedResponse(const SeenPixel& pixel, const Light& light)
{
    using namespace ColourResponseReference;

    const auto own = uniformBrightness(withHalo(pixel, light));
    auto c = expectedLocalContrast(pixel, light);
    c = airAndBalance(c, pixel, light);
    c = streetAir(c, pixel, light);

    return film(c, own, pixel, light);
}
} // namespace RenderTests
