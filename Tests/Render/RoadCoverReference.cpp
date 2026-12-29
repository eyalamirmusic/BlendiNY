// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "RoadCoverReference.h"

#include "GroundNoiseReference.h"

#include <blendiny/Render/CityCastings.h>

#include <algorithm>
#include <cmath>

namespace RoadCoverReference
{
using namespace GroundNoiseReference;

namespace
{
// Blended between texels, from 0 to 1. `down` starts at the top of the atlas.
double castingHeightAt(double right, double down)
{
    using blendiny::Render::cityCastingAtlasSize;
    static const auto bytes = blendiny::Render::cityCastingBytes();

    auto x = right * cityCastingAtlasSize - 0.5;
    auto y = down * cityCastingAtlasSize - 0.5;
    auto column = (int) std::floor(x);
    auto row = (int) std::floor(y);
    auto texel = [&](int toRight, int below)
    {
        auto index = (row + below) * cityCastingAtlasSize + column + toRight;
        return bytes[index * 4] / 255.0;
    };

    return lerped(lerped(texel(0, 0), texel(1, 0), x - column),
                  lerped(texel(0, 1), texel(1, 1), x - column),
                  y - row);
}
} // namespace

std::optional<Cover> coverIn(int column, int row)
{
    auto [r, g, b, a] = texelAt(column, row);
    auto extentX = 0.448 + 1.162 * a;
    auto extentY = 0.93 + 2.417 * b;

    if (g < 0.42)
        std::swap(extentX, extentY);

    if (!(r < 0.533
          || (r < 0.662 && a > 0.44 && std::min(extentX, extentY) > 0.693)))
        return std::nullopt;

    auto sideOf = [](double seed)
    { return seed * 19.0 - std::floor(seed * 19.0) >= 0.5 ? -1.0 : 1.0; };

    auto roomX = std::max(0.0, 8.56 - 2.0 * extentX - 1.124);
    auto roomY = std::max(0.0, 12.82 - 2.0 * extentY - 1.124);

    return Cover {(column + 0.5) * 8.56 + sideOf(b) * (r - 0.5) * roomX,
                  (row + 0.5) * 12.82 + sideOf(a) * (g - 0.5) * roomY,
                  0.361 + 0.063 * g};
}

Iron ironAt(int column, int row, double x, double y)
{
    auto cover = coverIn(column, row).value();
    auto [seedR, seedG, seedB, seedA] = texelAt(column, row);
    auto [chipsR, chipsG, chipsB, chipsA] = noiseAt(x * 27.0, y * 27.0);
    auto [gritR, gritG, gritB, gritA] = noiseAt(x * 131.0, y * 131.0);
    auto age = seedB;

    auto sine = 1.79 * (seedA - 0.5);
    auto length = std::hypot(1.0, sine);
    auto dx = x - cover.x;
    auto dy = y - cover.y;
    auto deltaX = (dx - sine * dy) / length;
    auto deltaY = (sine * dx + dy) / length;
    auto atX = deltaX / cover.radius;
    auto atY = deltaY / cover.radius;
    auto fromEdge = (std::hypot(atX, atY) - 1.0) * cover.radius;

    auto isElectric = seedR >= 0.326 && seedR < 0.539;
    auto isPlain = !isElectric && age < 0.578 && atY > 0.185;
    auto h = castingHeightAt((isElectric ? 0.75 : 0.25) + 0.231 * atX,
                             0.25 + 0.231 * (isPlain ? -atY : atY));

    auto oxide = smooth(0.19, 0.76, 0.59 * age + 0.233 * chipsR + 0.177 * gritR);
    auto crown = smooth(0.242, 0.49, h);
    auto patina = smooth(0.291, 0.679, 0.537 * chipsB + 0.296 * gritG + 0.167 * age);
    auto polish = smooth(0.392, 0.834, h) * (0.58 + 0.42 * gritA);
    auto streak = smooth(0.636, 0.862, 0.56 * chipsA + 0.44 * gritA);
    auto chip = smooth(0.422, 0.81, 0.52 * gritB + 0.48 * chipsA);
    auto slot = line(fromEdge + 0.026, 0.008);
    auto toe = line(fromEdge + 0.012, 0.009);
    auto burnish = toe * (0.414 + 0.569 * chipsA);

    auto film = 0.0;

    if (!isElectric && age > 0.953)
    {
        auto stripe =
            std::abs(deltaY + 0.017 + 0.039 * deltaX + 0.019 * (gritB - 0.5));
        film = (1.0 - smooth(0.029, 0.072, stripe))
               * (1.0 - smooth(0.178, 0.29, std::abs(deltaX))) * crown
               * smooth(0.218, 0.681, 0.63 * chipsA + 0.37 * gritR);
    }

    auto channel = [&](double fresh,
                       double rusty,
                       double worn,
                       double dark,
                       double shine,
                       double rim,
                       double mark)
    {
        auto metal = lerped(lerped(fresh, rusty, oxide), worn, polish * 0.71);
        metal *= 0.082 + h * h * (0.852 + 0.309 * chipsG + 0.539 * gritG);
        metal = lerped(metal, dark, 0.412 * patina * (1.0 - polish));
        metal += 0.108 * streak * shine * polish;
        metal *= 1.0 - 0.242 * chip * (1.0 - polish);
        metal = metal * (1.0 - 0.772 * slot) + rim * burnish;
        return (float) lerped(metal, mark, film * 0.627);
    };

    return {{channel(0.156, 0.193, 0.285, 0.077, 0.841, 0.171, 0.582),
             channel(0.163, 0.131, 0.278, 0.044, 0.856, 0.165, 0.072),
             channel(0.168, 0.097, 0.251, 0.023, 0.852, 0.148, 0.19)},
            (float) (0.606 - 0.317 * std::max(polish, burnish) + 0.106 * oxide)};
}
} // namespace RoadCoverReference
