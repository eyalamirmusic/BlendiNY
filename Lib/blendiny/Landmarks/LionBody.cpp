#include "LionCarving.h"

// From districts/librarySculpture.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LionCarving
{
namespace
{
void addTrunk(Carver& carver)
{
    carver.addSections({{-1.639f, 0.026f, 0.198f, 0.399f},
                        {-1.578f, 0.244f, 0.01f, 0.653f},
                        {-1.404f, 0.476f, 0.006f, 0.824f},
                        {-1.189f, 0.523f, -0.008f, 0.952f},
                        {-0.972f, 0.511f, 0.002f, 0.982f},
                        {-0.685f, 0.449f, 0.021f, 0.943f},
                        {-0.447f, 0.49f, 0.042f, 0.917f},
                        {-0.209f, 0.542f, 0.012f, 0.953f},
                        {-0.027f, 0.533f, -0.006f, 1.001f},
                        {0.161f, 0.512f, -0.012f, 1.119f},
                        {0.353f, 0.484f, 0.008f, 1.234f},
                        {0.524f, 0.458f, 0.026f, 1.056f},
                        {0.691f, 0.35f, 0.097f, 0.885f},
                        {0.829f, 0.181f, 0.193f, 0.671f},
                        {0.872f, 0.017f, 0.313f, 0.534f}},
                       {.sides = 16});
}

void addHindLeg(Carver& carver, float side)
{
    carver.addSections(sectionsOnSide({{-1.57f, 0.014f, 0.129f, 0.382f, 0.283f},
                                       {-1.453f, 0.098f, 0.017f, 0.569f, 0.347f},
                                       {-1.269f, 0.14f, 0.044f, 0.837f, 0.441f},
                                       {-1.082f, 0.163f, 0.083f, 1.032f, 0.469f},
                                       {-0.924f, 0.16f, 0.072f, 1.079f, 0.487f},
                                       {-0.828f, 0.142f, 0.04f, 1.003f, 0.498f},
                                       {-0.714f, 0.119f, 0.02f, 0.688f, 0.456f},
                                       {-0.647f, 0.081f, 0.081f, 0.474f, 0.414f},
                                       {-0.593f, 0.007f, 0.19f, 0.274f, 0.379f}},
                                      side),
                       {.sides = 11});

    carver.addLock(lockOnSide({{0.453f, 0.867f, -0.968f, 0.128f, 0.123f},
                               {0.556f, 0.781f, -1.032f, 0.148f, 0.181f},
                               {0.582f, 0.634f, -1.207f, 0.138f, 0.206f},
                               {0.571f, 0.423f, -1.334f, 0.139f, 0.19f},
                               {0.546f, 0.25f, -1.365f, 0.144f, 0.223f},
                               {0.514f, 0.136f, -1.263f, 0.139f, 0.18f},
                               {0.521f, 0.088f, -1.085f, 0.112f, 0.111f},
                               {0.513f, 0.089f, -0.881f, 0.106f, 0.101f},
                               {0.498f, 0.094f, -0.749f, 0.121f, 0.116f},
                               {0.496f, 0.109f, -0.693f, 0.064f, 0.073f}},
                              side),
                   {.sides = 9, .light = 0.967f});

    for (auto toe: {-1.f, 0.f, 1.f})
        carver.addLump({.middle = {side * 0.522f + toe * 0.052f, 0.106f, -0.694f},
                        .radii = {0.057f, 0.077f, 0.089f},
                        .light = 0.946f,
                        .tilt = toe * 0.194f});
}

void addToes(Carver& carver, float side)
{
    for (auto toe = 0; toe < 4; ++toe)
    {
        auto fromMiddle = (float) toe - 1.5f;
        auto x = side * (0.432f + fromMiddle * 0.092f);
        auto z = 1.788f - 0.034f * std::abs(fromMiddle) - 0.016f * fromMiddle;

        carver.addLock({{x, 0.123f, 1.518f, 0.023f, 0.027f},
                        {x, 0.142f, 1.588f, 0.047f, 0.052f},
                        {x, 0.122f, z - 0.072f, 0.062f, 0.082f},
                        {x, 0.087f, z - 0.011f, 0.059f, 0.08f},
                        {x, 0.034f, z + 0.016f, 0.043f, 0.054f},
                        {x, 0.001f, z - 0.038f, 0.007f, 0.009f}},
                       {.sides = 6, .light = 0.947f + 0.014f * (float) toe});
    }
}

void addForeleg(Carver& carver, float side)
{
    carver.addSections(sectionsOnSide({{-0.122f, 0.032f, 0.303f, 0.602f, 0.401f},
                                       {-0.024f, 0.105f, 0.157f, 0.837f, 0.413f},
                                       {0.136f, 0.168f, 0.065f, 0.957f, 0.392f},
                                       {0.25f, 0.204f, -0.012f, 0.968f, 0.381f},
                                       {0.409f, 0.209f, -0.011f, 0.826f, 0.388f},
                                       {0.583f, 0.183f, -0.009f, 0.551f, 0.384f},
                                       {0.741f, 0.157f, -0.011f, 0.362f, 0.393f},
                                       {1.024f, 0.138f, -0.014f, 0.281f, 0.412f},
                                       {1.258f, 0.136f, -0.012f, 0.236f, 0.439f},
                                       {1.432f, 0.143f, -0.019f, 0.195f, 0.447f},
                                       {1.551f, 0.171f, -0.006f, 0.211f, 0.438f},
                                       {1.661f, 0.179f, -0.025f, 0.196f, 0.424f},
                                       {1.704f, 0.136f, -0.023f, 0.144f, 0.424f},
                                       {1.739f, 0.049f, -0.011f, 0.083f, 0.42f}},
                                      side),
                       {.sides = 11});
    addToes(carver, side);

    // Tufts that curl over the back of the elbow.
    for (auto tuft = 0; tuft < 4; ++tuft)
    {
        auto shift = 0.036f * (float) tuft;

        carver.addLock(
            lockOnSide({{0.518f, 0.249f, 0.341f - shift, 0.046f},
                        {0.577f + shift * 0.66f, 0.189f, 0.271f - shift, 0.071f},
                        {0.601f + shift * 0.61f, 0.082f, 0.198f - shift, 0.063f},
                        {0.643f + shift * 0.483f, 0.023f, 0.166f - shift, 0.036f},
                        {0.66f + shift * 0.41f, 0.012f, 0.104f - shift, 0.017f},
                        {0.684f + shift * 0.391f, 0.021f, 0.061f - shift, 0.003f}},
                       side),
            {.sides = 4, .light = 0.91f + 0.038f * (float) tuft});
    }
}

void addTail(Carver& carver)
{
    auto side = -carver.lion;

    carver.addLock(lockOnSide({{-0.212f, 0.361f, -1.471f, 0.091f},
                               {-0.189f, 0.253f, -1.583f, 0.078f},
                               {-0.064f, 0.159f, -1.667f, 0.069f},
                               {0.131f, 0.109f, -1.675f, 0.066f},
                               {0.272f, 0.097f, -1.639f, 0.069f},
                               {0.373f, 0.083f, -1.572f, 0.06f},
                               {0.523f, 0.081f, -1.542f, 0.062f},
                               {0.636f, 0.074f, -1.595f, 0.059f},
                               {0.681f, 0.043f, -1.624f, 0.051f}},
                              side),
                   {.sides = 7, .light = 0.976f});

    for (auto strand: {-1.f, 0.f, 1.f})
    {
        auto shift = 0.031f * strand;

        carver.addLock(lockOnSide({{0.564f, 0.079f, -1.531f + shift, 0.053f},
                                   {0.678f, 0.066f, -1.576f + shift, 0.063f},
                                   {0.732f, 0.027f, -1.623f + shift, 0.036f},
                                   {0.769f, -0.043f, -1.679f + shift, 0.021f},
                                   {0.779f, -0.077f, -1.748f + shift, 0.004f}},
                                  side),
                       {.sides = 5, .light = 0.919f + 0.056f * strand});
    }
}
} // namespace

void carveBody(Carver& carver)
{
    carver.facial = 0.f;
    addTrunk(carver);

    for (auto side: {-1.f, 1.f})
    {
        addHindLeg(carver, side);
        addForeleg(carver, side);
    }

    addTail(carver);
}
} // namespace blendiny::Landmarks::LionCarving
