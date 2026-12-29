// Ported from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
#include "SidewalkReference.h"

#include "GroundNoiseReference.h"

#include <algorithm>
#include <cmath>

namespace SidewalkReference
{
using namespace GroundNoiseReference;

namespace
{
constexpr auto slabSize = 1.524;

// Of the original's formula, over the noise.
constexpr auto averageShade = 0.9629;

double toNearestMultiple(double at, double spacing)
{
    auto turns = at / spacing;
    return std::abs(turns - std::round(turns)) * spacing;
}
} // namespace

Vec3 Concrete::colourWith(const Vec3& average) const
{
    auto stained = [&](float mean, float factor, float mark)
    {
        auto bare = mean * factor / (float) averageShade;
        return bare + (mark - bare) * gum * 0.934f + gumRim;
    };

    return {stained(average.x, shade.x, gumColour.x),
            stained(average.y, shade.y, gumColour.y),
            stained(average.z, shade.z, gumColour.z)};
}

Concrete concreteAt(double x, double y)
{
    auto [largeR, largeG, largeB, largeA] = noiseAt(x * 0.119, y * 0.119);
    auto [wearR, wearG, wearB, wearA] = noiseAt(x * 0.578 + 13.0, y * 0.578 + 13.0);
    auto [grainR, grainG, grainB, grainA] = noiseAt(x * 2.17, y * 2.17);
    auto [chipsR, chipsG, chipsB, chipsA] = noiseAt(x * 27.0, y * 27.0);
    auto [gritR, gritG, gritB, gritA] = noiseAt(x * 131.0, y * 131.0);
    auto [stoneR, stoneG, stoneB, stoneA] = texelAt(x / slabSize, y / slabSize);
    auto [pourR, pourG, pourB, pourA] =
        texelAt(x / (3.0 * slabSize), y / (3.0 * slabSize));

    auto damp = smooth(
        0.56, 0.804, 0.37 * wearB + 0.28 * grainR + 0.28 * largeG + 0.07 * chipsR);
    auto patina = 0.844 + 0.178 * largeR + 0.094 * wearG + 0.055 * grainB;
    auto soak = smooth(
        0.48, 0.805, 0.36 * wearB + 0.31 * grainB + 0.27 * chipsR + 0.06 * gritG);
    auto markAge =
        smooth(0.39, 0.78, 0.438 * wearR + 0.35 * grainG + 0.212 * chipsG);
    auto old = smooth(0.32, 0.87, 0.42 * stoneR + 0.58 * pourB);
    auto fresh = smooth(0.671, 0.878, 0.45 * stoneG + 0.55 * pourR);
    auto graphite = smooth(0.437, 0.784, 0.46 * pourA + 0.21 * largeG);

    auto joint =
        std::min(toNearestMultiple(x, slabSize), toNearestMultiple(y, slabSize));
    auto expansion = std::min(toNearestMultiple(x, 3.0 * slabSize),
                              toNearestMultiple(y, 3.0 * slabSize));
    auto seam = line(joint, 0.008);
    auto skirt = line(joint, 0.061);
    auto sludge = line(expansion - 0.019, 0.041) * (0.196 + 0.804 * markAge);
    auto worn = 0.357 + 0.427 * old + 0.176 * graphite;
    auto dirt = worn * (0.51 * sludge + 0.27 * line(joint, 0.019));

    auto shade =
        (0.753 + 0.344 * stoneR + 0.146 * stoneB) * patina * (1.0 - 0.319 * damp)
        * (1.0 - 0.218 * line(joint, 0.018) - 0.566 * seam - 0.189 * skirt * soak)
        * (1.0 - dirt);

    auto cellX = x * 4.27;
    auto cellY = y * 4.27;
    auto [gumR, gumG, gumB, gumA] = texelAt(cellX, cellY);
    auto acrossGum = (cellX - std::floor(cellX) - 0.224 - 0.552 * gumR) * 0.237;
    auto alongGum = (cellY - std::floor(cellY) - 0.224 - 0.552 * gumG) * 0.307
                    + acrossGum * (gumB - 0.711);
    auto distance = std::hypot(acrossGum, alongGum) + 0.014 * (gritA - 0.5)
                    + 0.009 * (chipsG - 0.5);
    auto wornLine =
        smooth(0.199, 0.641, 0.57 * wearA + 0.28 * largeB + 0.15 * markAge);
    auto isPresent = gumB >= 1.0 - (0.041 + 0.061 * old);
    auto present =
        isPresent ? (0.43 + 0.57 * wornLine) * (1.0 - 0.683 * fresh) : 0.0;
    auto radius = 0.012 + 0.022 * gumG;
    auto gum = line(distance, radius) * present;
    auto pale = smooth(0.746, 0.962, gumA);

    auto tinted = [&](double cool, double warm)
    { return (float) (shade * lerped(cool, warm, stoneA)); };
    auto marked = [&](double dark, double light)
    { return (float) lerped(dark + 0.042 * gumR, light, pale); };

    return {
        .shade = {tinted(0.965, 1.073), tinted(0.981, 1.026), tinted(1.019, 0.944)},
        .gum = (float) gum,
        .gumColour = {marked(0.014, 0.369),
                      marked(0.013, 0.342),
                      marked(0.012, 0.313)},
        .gumRim =
            (float) (line(distance - radius, 0.0034) * present * 0.069 * gritR),
        .dirt = (float) dirt,
        .smoothness = (float) (0.128 * gum + 0.159 * skirt * soak)};
}
} // namespace SidewalkReference
