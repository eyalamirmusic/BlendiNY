#include "LionCarving.h"

#include <utility>

// From districts/librarySculpture.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LionCarving
{
namespace
{
constexpr auto maneFoot = 0.16f;
constexpr auto maneTop = 1.94f;

// Its height, its half width, and how far forward its front and its back are.
using ManeRing = std::array<float, 4>;

const LibertySculpt::Table<4>& maneRings()
{
    static const auto rings =
        LibertySculpt::Table<4> {{0.16f, 0.114f, 0.814f, 0.389f},
                                 {0.277f, 0.21f, 0.917f, 0.24f},
                                 {0.414f, 0.278f, 0.995f, 0.137f},
                                 {0.567f, 0.348f, 1.064f, 0.082f},
                                 {0.749f, 0.421f, 1.092f, 0.039f},
                                 {0.902f, 0.483f, 1.109f, -0.009f},
                                 {0.994f, 0.559f, 1.084f, -0.059f},
                                 {1.11f, 0.593f, 1.055f, -0.068f},
                                 {1.274f, 0.605f, 0.993f, -0.029f},
                                 {1.424f, 0.585f, 0.923f, 0.014f},
                                 {1.581f, 0.498f, 0.854f, 0.081f},
                                 {1.689f, 0.422f, 0.791f, 0.132f},
                                 {1.781f, 0.332f, 0.826f, 0.235f},
                                 {1.863f, 0.276f, 0.79f, 0.336f},
                                 {1.908f, 0.189f, 0.755f, 0.468f},
                                 {1.935f, 0.102f, 0.704f, 0.557f},
                                 {1.941f, 0.022f, 0.623f, 0.591f}};
    return rings;
}

ManeRing maneRingAt(float height)
{
    auto& rings = maneRings();
    auto next = 1;

    while (next < rings.size() - 1 && rings[next][0] < height)
        ++next;

    auto& from = rings[next - 1];
    auto& to = rings[next];
    auto share = std::clamp((height - from[0]) / (to[0] - from[0]), 0.f, 1.f);
    auto result = ManeRing {};

    for (auto i = std::size_t {}; i < result.size(); ++i)
        result[i] = from[i] + (to[i] - from[i]) * share;

    return result;
}

// A lock of hair that lies on the mane, and rises from it.
struct Curl
{
    // From the bottom up: the height, radians from the front, half the width in
    // radians and the depth.
    LibertySculpt::Table<4> path {};

    float light = 1.f;
};

const eacp::Vector<Curl>& maneCurls()
{
    static const auto curls =
        eacp::Vector<Curl> {{{{0.391f, 0.233f, 0.018f, 0.008f},
                              {0.571f, 0.48f, 0.183f, 0.082f},
                              {0.734f, 0.429f, 0.237f, 0.068f},
                              {0.915f, 0.253f, 0.174f, 0.071f},
                              {1.014f, 0.392f, 0.281f, 0.063f},
                              {1.164f, 0.634f, 0.239f, 0.081f},
                              {1.328f, 0.592f, 0.071f, 0.016f}},
                             1.083f},
                            {{{0.487f, 0.753f, 0.067f, 0.019f},
                              {0.658f, 0.633f, 0.213f, 0.067f},
                              {0.84f, 0.798f, 0.246f, 0.092f},
                              {0.997f, 1.116f, 0.261f, 0.097f},
                              {1.221f, 1.415f, 0.263f, 0.084f},
                              {1.359f, 1.41f, 0.197f, 0.082f},
                              {1.551f, 1.139f, 0.213f, 0.063f},
                              {1.716f, 0.929f, 0.055f, 0.017f}},
                             1.109f},
                            {{{0.637f, 0.898f, 0.027f, 0.019f},
                              {0.794f, 0.99f, 0.125f, 0.064f},
                              {0.961f, 1.305f, 0.158f, 0.071f},
                              {1.163f, 1.641f, 0.176f, 0.084f},
                              {1.344f, 1.729f, 0.127f, 0.087f},
                              {1.578f, 1.425f, 0.158f, 0.078f},
                              {1.761f, 1.144f, 0.131f, 0.047f},
                              {1.811f, 0.974f, 0.044f, 0.011f}},
                             1.163f},
                            {{{0.748f, 1.311f, 0.026f, 0.017f},
                              {0.904f, 1.391f, 0.166f, 0.081f},
                              {1.034f, 1.796f, 0.287f, 0.072f},
                              {1.239f, 2.042f, 0.232f, 0.06f},
                              {1.481f, 1.967f, 0.24f, 0.131f},
                              {1.649f, 1.864f, 0.251f, 0.076f},
                              {1.776f, 1.481f, 0.122f, 0.052f},
                              {1.853f, 1.251f, 0.024f, 0.017f}},
                             1.033f},
                            {{{0.931f, 2.229f, 0.022f, 0.007f},
                              {1.011f, 2.42f, 0.119f, 0.056f},
                              {1.107f, 2.311f, 0.225f, 0.071f},
                              {1.394f, 2.407f, 0.193f, 0.086f},
                              {1.562f, 2.254f, 0.173f, 0.091f},
                              {1.733f, 2.148f, 0.121f, 0.075f},
                              {1.823f, 2.386f, 0.02f, 0.009f}},
                             1.037f},
                            {{{0.911f, 0.832f, 0.021f, 0.02f},
                              {1.092f, 0.889f, 0.142f, 0.085f},
                              {1.273f, 1.064f, 0.243f, 0.14f},
                              {1.496f, 1.068f, 0.235f, 0.083f},
                              {1.693f, 0.762f, 0.031f, 0.019f}},
                             1.071f},
                            {{{0.312f, 0.061f, 0.019f, 0.009f},
                              {0.477f, 0.142f, 0.15f, 0.052f},
                              {0.643f, 0.321f, 0.134f, 0.107f},
                              {0.813f, 0.217f, 0.127f, 0.091f},
                              {1.016f, 0.109f, 0.099f, 0.051f},
                              {1.062f, 0.046f, 0.056f, 0.011f}},
                             1.061f}};
    return curls;
}

struct Relief
{
    float depth = 0.f;
    float light = 1.f;
};

// `turn` is in radians from the front, to either side.
Relief reliefOf(const Curl& curl, float turn, float height)
{
    constexpr auto sunk = 0.015f;
    constexpr auto pi = LibertySculpt::fullTurn * 0.5f;
    auto& path = curl.path;

    if (height <= path.front()[0] || height >= path.back()[0])
        return {};

    auto next = 1;

    while (path[next][0] < height)
        ++next;

    auto inStep = (height - path[next - 1][0]) / (path[next][0] - path[next - 1][0]);
    auto share = ((float) (next - 1) + inStep) / (float) (path.size() - 1);
    auto [unused, middle, halfWidth, depth] = LibertySculpt::alongTable(path, share);
    auto across = 0.5f + 0.5f * (turn - middle) / halfWidth;

    if (across <= 0.f || across >= 1.f)
        return {};

    auto rise = std::sin(across * pi);
    auto crest = 0.78f + 0.216f * std::sin(2.2f * pi * across)
                 + 0.077f * std::cos(7.f * pi * across);

    return {depth * std::pow(rise, 0.479f) * crest - sunk,
            curl.light
                * (0.799f + 0.184f * rise + 0.057f * std::sin(5.f * pi * across))};
}

LibertySculpt::SkinPoint manePoint(float turn, float height)
{
    constexpr auto pi = LibertySculpt::fullTurn * 0.5f;

    auto [unused, halfWidth, front, back] = maneRingAt(height);
    auto fromFront = std::abs(turn);
    auto relief = Relief {};

    for (auto& curl: maneCurls())
    {
        auto candidate = reliefOf(curl, fromFront, height);

        if (candidate.depth > relief.depth)
            relief = candidate;
    }

    auto climb = std::clamp((height - 0.44f) / 1.26f, 0.f, 1.f);
    auto twist = 0.587f * std::sin((climb - 0.188f) * pi) - 0.123f;
    auto sweep = fromFront - twist * (0.552f + 0.42f * std::sin(fromFront));
    auto furrow =
        0.5f
        + 0.5f
              * std::cos(10.612f * sweep + 0.339f * std::sin(5.2f * fromFront)
                         + 0.17f * std::sin(11.f * height));

    auto gain = std::min({1.f,
                          std::max(0.038f, (height - 0.198f) * 1.925f),
                          std::max(0.071f, (1.949f - height) * 4.42f)});
    auto depth =
        gain * (0.031f * (furrow - 0.193f) - 0.039f * std::pow(1.f - furrow, 5.f))
        + relief.depth;

    return {
        {(halfWidth + depth) * std::sin(turn),
         height,
         0.5f * (front + back) + (0.5f * (front - back) + depth) * std::cos(turn)},
        relief.light * (0.833f + 0.145f * furrow)};
}

void addRuff(Carver& carver)
{
    constexpr auto sides = 52;
    constexpr auto rows = 25;

    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true, .hasCaps = true};

    for (auto row = 0; row <= rows; ++row)
        for (auto side = 0; side < sides; ++side)
        {
            auto height =
                maneFoot + (maneTop - maneFoot) * (float) row / (float) rows;
            auto turn =
                LibertySculpt::fullTurn * ((float) side / (float) sides - 0.5f);
            auto [at, light] = manePoint(turn, height);
            carver.addPoint(loft, at, light);
        }

    carver.add(std::move(loft));
}

void addCheek(Carver& carver, float side)
{
    carver.facial = 0.839f;
    carver.addLock(lockOnSide({{0.304f, 1.608f, 0.749f, 0.024f},
                               {0.365f, 1.545f, 0.843f, 0.067f, 0.089f},
                               {0.398f, 1.448f, 0.934f, 0.063f, 0.128f},
                               {0.362f, 1.314f, 1.029f, 0.078f, 0.111f},
                               {0.273f, 1.228f, 1.097f, 0.048f, 0.087f},
                               {0.183f, 1.189f, 1.122f, 0.014f}},
                              side),
                   {.sides = 9, .light = 1.035f, .grooves = 3});
    carver.addLock(lockOnSide({{0.372f, 1.556f, 0.731f, 0.013f},
                               {0.427f, 1.458f, 0.861f, 0.03f, 0.061f},
                               {0.456f, 1.344f, 0.953f, 0.062f, 0.086f},
                               {0.392f, 1.221f, 1.066f, 0.047f, 0.061f},
                               {0.301f, 1.166f, 1.104f, 0.046f, 0.045f},
                               {0.244f, 1.164f, 1.117f, 0.009f}},
                              side),
                   {.sides = 8, .light = 0.977f, .grooves = 3});
    carver.addLock(lockOnSide({{0.341f, 1.498f, 0.978f, 0.011f},
                               {0.377f, 1.404f, 1.032f, 0.017f},
                               {0.352f, 1.313f, 1.109f, 0.022f},
                               {0.247f, 1.223f, 1.146f, 0.007f}},
                              side),
                   {.sides = 5, .light = 1.051f});
}

void addBeard(Carver& carver, float side)
{
    carver.facial = 0.384f;
    carver.addLock(lockOnSide({{0.128f, 1.118f, 1.031f, 0.078f},
                               {0.116f, 1.036f, 1.106f, 0.064f},
                               {0.109f, 0.968f, 1.161f, 0.082f},
                               {0.058f, 0.886f, 1.185f, 0.049f},
                               {0.061f, 0.823f, 1.163f, 0.019f},
                               {0.089f, 0.793f, 1.116f, 0.004f}},
                              side),
                   {.sides = 8, .light = 0.957f, .grooves = 3});
}

void addCrest(Carver& carver)
{
    carver.facial = 0.f;

    for (auto strand = -2; strand <= 2; ++strand)
    {
        auto x = 0.074f * (float) strand;
        auto drop = 0.013f * (float) std::abs(strand);
        auto lion = carver.lion;

        carver.addLock({{x * 0.618f, 1.752f, 0.901f, 0.007f},
                        {x * 0.889f, 1.808f - drop, 0.79f, 0.048f, 0.034f},
                        {x + 0.031f * lion, 1.884f - drop, 0.68f, 0.064f, 0.055f},
                        {x + 0.026f * lion, 1.868f - drop, 0.508f, 0.051f, 0.042f},
                        {x - 0.012f, 1.786f - drop, 0.325f, 0.045f, 0.036f},
                        {x * 0.747f - 0.037f * lion, 1.66f - drop, 0.177f, 0.022f},
                        {x * 0.511f, 1.512f, 0.134f, 0.004f}},
                       {.sides = 5, .light = 1.021f + 0.021f * (float) strand});
    }
}
} // namespace

void carveMane(Carver& carver)
{
    carver.facial = 0.f;
    addRuff(carver);

    for (auto side: {-1.f, 1.f})
    {
        addCheek(carver, side);
        addBeard(carver, side);
    }

    addCrest(carver);
}
} // namespace blendiny::Landmarks::LionCarving
