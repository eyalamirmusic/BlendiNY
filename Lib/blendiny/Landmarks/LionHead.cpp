#include "LionCarving.h"

// From districts/librarySculpture.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LionCarving
{
namespace
{
// What makes one lion's face unlike the other's.
struct FaceLine
{
    float middle = 0.f;
    float lift = 0.f;
};

void addSkull(Carver& carver, const FaceLine& face)
{
    auto [x, lift] = face;

    carver.addSections({{0.365f, 0.023f, 1.224f, 1.539f},
                        {0.48f, 0.253f, 1.168f, 1.714f},
                        {0.621f, 0.319f, 1.093f, 1.794f, x * 0.5f},
                        {0.792f, 0.356f, 1.143f, 1.795f, x * 0.696f},
                        {0.917f, 0.317f, 1.211f, 1.729f, x},
                        {1.037f, 0.239f, 1.253f, 1.651f, x},
                        {1.116f, 0.147f, 1.294f, 1.554f + lift, x},
                        {1.218f, 0.119f, 1.297f, 1.489f + lift, x},
                        {1.277f, 0.039f, 1.346f, 1.45f + lift, x}},
                       {.sides = 15});
}

void addJaws(Carver& carver, const FaceLine& face)
{
    auto [x, lift] = face;

    carver.addSections({{0.738f, 0.014f, 0.996f, 1.377f, x},
                        {0.843f, 0.187f, 0.982f, 1.332f, x},
                        {0.996f, 0.172f, 1.038f, 1.277f, x},
                        {1.105f, 0.157f, 1.043f, 1.233f, x},
                        {1.188f, 0.124f, 1.095f, 1.217f, x},
                        {1.231f, 0.031f, 1.137f, 1.174f, x}},
                       {.sides = 11, .light = 0.928f});

    constexpr auto insideTheMouth = 0.403f;
    carver.addSections({{0.943f, 0.094f, 1.198f, 1.291f, x},
                        {1.113f, 0.168f, 1.191f, 1.296f, x},
                        {1.222f, 0.128f, 1.21f, 1.253f, x},
                        {1.252f, 0.044f, 1.228f, 1.251f, x}},
                       {.sides = 9, .light = insideTheMouth});

    carver.addSections({{0.934f, 0.211f, 1.284f, 1.456f, x},
                        {1.046f, 0.242f, 1.254f, 1.477f, x},
                        {1.154f, 0.219f, 1.253f, 1.46f, x},
                        {1.253f, 0.198f, 1.242f, 1.443f + lift, x},
                        {1.302f, 0.16f, 1.262f, 1.428f + lift, x},
                        {1.337f, 0.126f, 1.289f, 1.402f + lift, x},
                        {1.346f, 0.082f, 1.313f, 1.38f + lift, x}},
                       {.sides = 13, .light = 0.982f});
}

void addBridgeOfNose(Carver& carver, const FaceLine& face)
{
    auto [x, lift] = face;

    carver.addSections({{0.987f, 0.141f, 1.39f, 1.676f, x},
                        {1.063f, 0.109f, 1.378f, 1.623f + lift, x},
                        {1.128f, 0.089f, 1.355f, 1.567f + lift, x},
                        {1.261f, 0.093f, 1.374f, 1.524f + lift, x},
                        {1.319f, 0.072f, 1.362f, 1.493f + lift, x},
                        {1.346f, 0.017f, 1.391f, 1.433f + lift, x}},
                       {.sides = 10, .light = 1.026f});
}

void addMuzzle(Carver& carver, const FaceLine& face, float side)
{
    auto [x, lift] = face;

    auto addLine = [&](const LockPath& path, const Finish& finish)
    { carver.addLock(lockOnSide(path, side, x), finish); };

    carver.addSections(sectionsOnSide({{0.758f, 0.037f, 1.232f, 1.481f, 0.246f},
                                       {0.866f, 0.091f, 1.287f, 1.537f, 0.233f},
                                       {0.946f, 0.122f, 1.283f, 1.519f, 0.19f},
                                       {1.057f, 0.114f, 1.317f, 1.486f, 0.145f},
                                       {1.132f, 0.067f, 1.313f, 1.417f, 0.142f},
                                       {1.165f, 0.016f, 1.334f, 1.398f, 0.11f}},
                                      side,
                                      x),
                       {.sides = 9, .light = 0.986f});

    addLine({{0.201f, 1.338f, 1.106f, 0.031f},
             {0.189f, 1.314f, 1.224f, 0.029f},
             {0.147f, 1.301f, 1.304f, 0.046f},
             {0.087f, 1.295f, 1.327f, 0.041f},
             {0.016f, 1.301f, 1.329f, 0.021f}},
            {.sides = 6, .light = 1.018f});

    constexpr auto lipLine = 0.462f;
    addLine({{0.022f, 1.236f, 1.306f, 0.018f},
             {0.091f, 1.207f, 1.257f, 0.021f},
             {0.158f, 1.223f, 1.17f, 0.016f},
             {0.207f, 1.247f, 1.07f, 0.011f},
             {0.231f, 1.267f, 1.017f, 0.003f}},
            {.sides = 5, .light = lipLine});

    addLine({{0.004f, 1.407f, 1.344f, 0.031f},
             {0.071f, 1.456f + lift, 1.341f, 0.038f},
             {0.103f, 1.46f + lift, 1.323f, 0.023f},
             {0.127f, 1.427f + lift, 1.299f, 0.007f}},
            {.sides = 6, .light = 0.758f});

    constexpr auto nostril = 0.364f;
    carver.addLump({.middle = {x + side * 0.069f, 1.421f + lift, 1.364f},
                    .radii = {0.042f, 0.023f, 0.016f},
                    .light = nostril,
                    .tilt = -0.493f * side});
}

void addEye(Carver& carver, float middle, float side)
{
    auto addLine = [&](const LockPath& path, const Finish& finish)
    { carver.addLock(lockOnSide(path, side, middle), finish); };

    auto x = middle + side * 0.151f;
    constexpr auto socket = 0.417f;
    constexpr auto pupil = 0.454f;

    carver.addLump({.middle = {x, 1.562f, 1.073f},
                    .radii = {0.086f, 0.054f, 0.043f},
                    .light = socket,
                    .tilt = side * 0.866f});
    carver.addLump({.middle = {x + side * 0.002f, 1.554f, 1.101f},
                    .radii = {0.049f, 0.032f, 0.023f},
                    .light = 0.853f,
                    .tilt = side * 0.904f});
    carver.addLump({.middle = {x + side * 0.002f, 1.558f, 1.124f},
                    .radii = {0.017f, 0.017f, 0.007f},
                    .light = pupil});

    addLine({{0.077f, 1.551f, 1.124f, 0.011f},
             {0.119f, 1.571f, 1.127f, 0.014f},
             {0.167f, 1.577f, 1.117f, 0.013f},
             {0.219f, 1.579f, 1.084f, 0.019f},
             {0.263f, 1.566f, 1.031f, 0.005f}},
            {.sides = 4, .light = 0.878f});
    addLine({{0.106f, 1.544f, 1.123f, 0.011f},
             {0.154f, 1.537f, 1.118f, 0.014f},
             {0.211f, 1.54f, 1.097f, 0.014f},
             {0.247f, 1.556f, 1.051f, 0.016f},
             {0.267f, 1.551f, 1.027f, 0.004f}},
            {.sides = 4, .light = 0.916f});
    addLine({{0.041f, 1.603f, 1.056f, 0.051f},
             {0.104f, 1.616f, 1.098f, 0.055f},
             {0.172f, 1.629f, 1.061f, 0.052f},
             {0.241f, 1.618f, 1.012f, 0.042f},
             {0.299f, 1.622f, 0.947f, 0.033f},
             {0.32f, 1.59f, 0.91f, 0.012f}},
            {.sides = 7, .light = 1.047f});
    addLine({{0.061f, 1.626f, 1.087f, 0.022f},
             {0.082f, 1.689f, 1.007f, 0.036f},
             {0.077f, 1.729f, 0.962f, 0.031f},
             {0.042f, 1.771f, 0.896f, 0.009f}},
            {.sides = 6, .light = 1.037f});
}

void addEar(Carver& carver, float middle, float side)
{
    constexpr auto hollow = 0.514f;

    carver.addLump({.middle = {middle + side * 0.344f, 1.646f, 0.713f},
                    .radii = {0.124f, 0.144f, 0.096f},
                    .light = 0.952f,
                    .tilt = side * 0.761f});
    carver.addLump({.middle = {middle + side * 0.376f, 1.648f, 0.766f},
                    .radii = {0.086f, 0.091f, 0.058f},
                    .light = hollow,
                    .tilt = side * 0.795f});
    carver.addLock(lockOnSide({{0.247f, 1.669f, 0.791f, 0.022f},
                               {0.301f, 1.74f, 0.772f, 0.047f},
                               {0.377f, 1.757f, 0.78f, 0.042f},
                               {0.441f, 1.714f, 0.773f, 0.039f},
                               {0.461f, 1.656f, 0.768f, 0.031f},
                               {0.428f, 1.593f, 0.766f, 0.024f},
                               {0.404f, 1.556f, 0.738f, 0.011f}},
                              side,
                              middle),
                   {.sides = 6, .light = 1.073f});
}
} // namespace

void carveHead(Carver& carver)
{
    auto face = FaceLine {.middle = carver.lion * 0.027f,
                          .lift = carver.lion > 0.f ? -0.01f : 0.009f};

    carver.facial = 1.f;
    addSkull(carver, face);
    addJaws(carver, face);
    addBridgeOfNose(carver, face);

    for (auto side: {-1.f, 1.f})
    {
        addMuzzle(carver, face, side);
        addEye(carver, face.middle, side);
        addEar(carver, face.middle, side);
    }

    carver.facial = 0.f;
}
} // namespace blendiny::Landmarks::LionCarving
