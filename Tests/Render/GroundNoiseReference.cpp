#include "GroundNoiseReference.h"

#include <blendiny/Render/GroundNoise.h>

#include <algorithm>
#include <cmath>

namespace GroundNoiseReference
{
namespace
{
int wrappedTexel(double texel)
{
    constexpr auto size = blendiny::Render::groundNoiseSize;
    return (int) std::floor(texel) & (size - 1);
}
} // namespace

Four texelAt(double x, double y)
{
    static const auto bytes = blendiny::Render::groundNoiseBytes();
    auto first =
        (wrappedTexel(y) * blendiny::Render::groundNoiseSize + wrappedTexel(x)) * 4;
    auto texel = Four {};

    for (auto channel = 0; channel < 4; ++channel)
        texel[(std::size_t) channel] = bytes[first + channel] / 255.0;

    return texel;
}

double lerped(double from, double to, double share)
{
    return from + (to - from) * share;
}

Four noiseAt(double x, double y)
{
    x -= 0.5;
    y -= 0.5;
    auto shareX = x - std::floor(x);
    auto shareY = y - std::floor(y);
    auto corners = std::array {texelAt(x, y),
                               texelAt(x + 1.0, y),
                               texelAt(x, y + 1.0),
                               texelAt(x + 1.0, y + 1.0)};
    auto noise = Four {};

    for (auto channel = std::size_t {0}; channel < 4; ++channel)
        noise[channel] =
            lerped(lerped(corners[0][channel], corners[1][channel], shareX),
                   lerped(corners[2][channel], corners[3][channel], shareX),
                   shareY);

    return noise;
}

double smooth(double start, double end, double value)
{
    auto share = std::clamp((value - start) / (end - start), 0.0, 1.0);
    return share * share * (3.0 - 2.0 * share);
}

double line(double distance, double halfWidth)
{
    constexpr auto pixel = 0.0005;
    return 1.0
           - smooth(std::max(0.0, halfWidth - pixel),
                    halfWidth + pixel,
                    std::abs(distance));
}
} // namespace GroundNoiseReference
