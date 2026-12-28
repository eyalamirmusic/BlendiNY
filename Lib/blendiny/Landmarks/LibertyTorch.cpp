#include "LibertyFigure.h"

// The formulas and the sizes are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace LibertyTorch
{
using namespace LibertySculpt;

constexpr auto gold = Shapes::SrgbColour {0xf4, 0xc3, 0x59};

void addShoulderAndForearm(Sculptor& statue)
{
    statue.addTube({.path = {LibertyFigure::torchShoulder,
                             roundAt(-4.54f, 28.39f, 1.31f, 1.568f),
                             roundAt(-5.142f, 30.34f, 1.64f, 1.41f),
                             roundAt(-5.742f, 32.15f, 2.34f, 1.251f),
                             roundAt(-6.167f, 33.04f, 2.64f, 1.153f),
                             roundAt(-6.417f, 34.4f, 3.02f, 1.163f),
                             roundAt(-6.63f, 35.89f, 3.68f, 1.048f),
                             roundAt(-6.976f, 37.83f, 4.158f, 0.898f),
                             roundAt(-7.127f, 39.42f, 4.545f, 0.893f)},
                    .sides = 20,
                    .rows = 16});
}

void addSleeve(Sculptor& statue)
{
    constexpr auto numFolds = 6;

    statue.addTube({.path = {roundAt(-3.18f, 23.16f, 0.15f, 0.97f),
                             roundAt(-3.86f, 24.48f, 0.72f, 2.03f),
                             roundAt(-4.45f, 26.5f, 0.83f, 2.17f),
                             roundAt(-4.97f, 27.93f, 1.12f, 1.97f),
                             roundAt(-5.26f, 29.22f, 1.52f, 1.56f),
                             roundAt(-5.36f, 29.55f, 1.56f, 1.21f)},
                    .sides = 32,
                    .rows = 12,
                    .light = 0.9f,
                    .grooves = 8});

    for (auto index = 0; index < numFolds; ++index)
    {
        auto step = (float) index;
        auto x = -3.17f - step * 0.197f;
        auto y = 23.55f + step * 0.61f;

        // Out of the sleeve, which is wider further up.
        auto z = step * 0.11f;
        auto side = x - step * 0.08f;

        statue.addTube({.path = {roundAt(x + 0.25f, y + 1.8f, 2.09f, 0.044f),
                                 roundAt(x - 0.22f, y + 0.86f, 2.56f + z, 0.17f),
                                 roundAt(x - 1.16f, y + 0.14f, 2.55f + z, 0.31f),
                                 roundAt(side - 1.84f, y + 0.56f, 2.25f + z, 0.24f),
                                 roundAt(side - 2.08f, y + 1.26f, 1.34f + z, 0.26f),
                                 roundAt(x - 1.79f, y + 2.18f, 0.51f, 0.13f)},
                        .sides = 6,
                        .rows = 10,
                        .light = 0.92f + step * 0.039f});
    }
}

void addFinger(Sculptor& torch, int index)
{
    auto step = (float) index;
    auto y = 38.549f + step * 0.458f;
    auto size = std::array {0.807f, 1.f, 1.037f, 0.966f}[(std::size_t) index];
    auto tip = std::array {-0.226f, 0.004f, 0.059f, 0.014f}[(std::size_t) index];

    torch.addTube({.path = {roundAt(0.38f, y + 0.083f, -0.628f, 0.242f),
                            roundAt(0.007f, y - 0.003f, -0.804f, 0.248f * size),
                            roundAt(-0.51f, y, -0.593f, 0.27f * size),
                            roundAt(-0.773f, y + 0.057f, -0.198f, 0.257f * size),
                            roundAt(-0.761f, y + 0.095f, 0.232f, 0.235f * size),
                            roundAt(-0.514f, y + 0.211f, 0.618f, 0.239f * size),
                            roundAt(tip - 0.29f, y + 0.213f, 0.75f, 0.209f * size),
                            roundAt(tip - 0.03f, y + 0.224f, 0.779f, 0.208f * size),
                            roundAt(tip + 0.178f, y + 0.248f, 0.739f, 0.174f * size),
                            roundAt(tip + 0.289f, y + 0.263f, 0.669f, 0.13f * size),
                            roundAt(tip + 0.343f, y + 0.197f, 0.622f, 0.039f)},
                   .sides = 7,
                   .rows = 14,
                   .light = 1.022f - 0.02f * step,
                   .guide = {0.f, 1.f, 0.f}});
}

void addHand(Sculptor& torch)
{
    constexpr auto numFingers = 4;

    torch.addTube({.path = {{0.683f, 37.664f, -0.558f, 0.83f, 0.71f},
                            {0.765f, 38.488f, -0.233f, 0.772f, 0.72f},
                            {0.68f, 39.181f, -0.147f, 0.708f, 0.79f},
                            {0.56f, 39.851f, -0.128f, 0.713f, 0.731f},
                            {0.417f, 40.417f, -0.116f, 0.608f, 0.537f},
                            {0.23f, 40.572f, 0.024f, 0.196f, 0.37f}},
                   .sides = 12,
                   .rows = 10,
                   .light = 0.844f});

    for (auto index = 0; index < numFingers; ++index)
        addFinger(torch, index);

    torch.addTube({.path = {roundAt(0.83f, 38.982f, 0.019f, 0.418f),
                            roundAt(1.033f, 39.357f, 0.306f, 0.458f),
                            roundAt(0.919f, 39.724f, 0.499f, 0.402f),
                            roundAt(0.59f, 40.029f, 0.693f, 0.293f),
                            roundAt(0.237f, 40.402f, 0.821f, 0.301f),
                            roundAt(-0.137f, 40.561f, 0.802f, 0.224f),
                            roundAt(-0.291f, 40.509f, 0.751f, 0.119f)},
                   .sides = 8,
                   .rows = 10,
                   .light = 0.926f});
}

void addHandleAndBalcony(Sculptor& torch)
{
    static const auto courses = Table<2> {
        {36.f, 0.01f},     {36.25f, 0.21f}, {36.7f, 0.38f},   {36.85f, 0.63f},
        {37.f, 0.65f},     {37.12f, 0.5f},  {37.19f, 0.635f}, {37.26f, 0.5f},
        {37.48f, 0.55f},   {38.31f, 0.55f}, {39.61f, 0.585f}, {40.7f, 0.71f},
        {40.94f, 0.95f},   {41.11f, 1.48f}, {41.23f, 1.71f},  {41.41f, 1.72f},
        {41.46f, 1.762f},  {41.522f, 1.7f}, {41.48f, 1.645f}, {41.44f, 1.6f},
        {41.441f, 0.861f}, {41.45f, 0.86f}, {41.88f, 1.02f},  {42.31f, 0.96f},
        {42.45f, 1.1f},    {42.55f, 0.89f}};

    constexpr auto sides = 24;
    auto last = courses.size() - 1;

    torch.addSkin(sides,
                  last,
                  [&](float share, float around)
                  {
                      auto row = (int) std::lround(share * (float) last);
                      auto [y, radius] = courses[row];
                      auto turn = fullTurn * around;

                      return SkinPoint {
                          {radius * std::sin(turn), y, radius * std::cos(turn)},
                          0.71f + 0.18f * std::sin(y * 9.f)};
                  });

    for (auto height: {42.799f, 42.951f})
        torch.addHoop(height, 0.738f, 0.071f, sides);
}

void addRailing(Sculptor& torch)
{
    constexpr auto numBalusters = 20;

    torch.addHoop(42.41f, 1.71f, 0.045f, 2 * numBalusters);
    torch.addHoop(41.95f, 1.71f, 0.025f, 2 * numBalusters);

    for (auto index = 0; index < numBalusters; ++index)
    {
        constexpr auto radius = 1.71f;
        constexpr auto thickness = 0.05f;

        auto turn = fullTurn * (float) index / numBalusters;
        auto outwards = Vec3 {std::sin(turn), 0.f, std::cos(turn)};
        auto [x, y, z] = outwards * radius;

        torch.addTube({.path = {roundAt(x, 41.408f, z, thickness),
                                roundAt(x, 42.42f, z, thickness)},
                       .sides = 4,
                       .guide = outwards});
    }
}

void addFlame(Sculptor& torch)
{
    // The height, how far it is blown to the right, and the radius.
    static const auto shape = Table<3> {{42.51f, 0.f, 0.583f},
                                        {42.961f, -0.063f, 0.699f},
                                        {43.155f, -0.316f, 1.052f},
                                        {43.655f, -0.261f, 1.178f},
                                        {44.156f, -0.066f, 1.211f},
                                        {44.608f, 0.173f, 0.953f},
                                        {45.088f, 0.972f, 0.606f},
                                        {45.511f, 1.411f, 0.269f},
                                        {46.05f, 1.562f, 0.012f}};

    constexpr auto numTongues = 5;

    auto flame = Sculptor {torch.solids, torch.place, gold};

    flame.addSkin(
        32,
        20,
        [&](float share, float around)
        {
            auto [y, x, radius] = alongTable(shape, share);
            auto turn = fullTurn * around;
            auto lift = 0.146f * std::sin(turn * 4.f - 6.f * share)
                        * std::sin(fullTurn * 0.5f * share);
            auto reach = radius
                         * (0.981f + 0.069f * std::sin(turn * 8.f - 11.f * share)
                            + 0.038f * std::cos(turn * 11.f - 10.f * share));

            return SkinPoint {{x + std::sin(turn) * reach,
                               y + lift,
                               std::cos(turn) * reach * 0.83f - 0.18f * share}};
        });

    for (auto index = 0; index < numTongues; ++index)
    {
        auto step = (float) index;
        auto tongue = Tube {.sides = 8, .rows = 8};
        auto turn = fullTurn * step / numTongues;
        auto drift = 0.f;

        for (auto [radius, y, thickness]:
             Table<3> {{0.52f, 43.106f, 0.231f},
                       {0.906f, 43.464f, 0.476f},
                       {1.149f, 43.987f, 0.383f},
                       {1.224f, 44.419f + step * 0.135f, 0.241f},
                       {1.177f, 44.762f + step * 0.131f, 0.008f}})
        {
            tongue.path.add(roundAt(radius * std::cos(turn) + drift - 0.292f,
                                    y,
                                    radius * std::sin(turn) * 0.81f,
                                    thickness));
            turn += 0.245f;
            drift += 0.116f;
        }

        flame.addTube(tongue);
    }
}
} // namespace LibertyTorch

void addLibertyTorch(Landmark& landmark)
{
    auto statue = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::body};
    LibertyTorch::addShoulderAndForearm(statue);
    LibertyTorch::addSleeve(statue);

    auto torch = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::torch};
    LibertyTorch::addHand(torch);
    LibertyTorch::addHandleAndBalcony(torch);
    LibertyTorch::addRailing(torch);
    LibertyTorch::addFlame(torch);
}
} // namespace blendiny::Landmarks
