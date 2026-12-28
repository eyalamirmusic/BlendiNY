#include "LibertyFigure.h"

#include <algorithm>

// The formulas and the sizes are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace LibertyRobe
{
using namespace LibertySculpt;

constexpr auto clothSides = 33;

SkinPoint tunicAt(float share, float around)
{
    // The height, the middle, and the half width and depth.
    static const auto rows = Table<5> {{0.02f, 0.12f, 0.02f, 5.12f, 4.52f},
                                       {0.78f, 0.21f, -0.22f, 4.91f, 4.55f},
                                       {3.f, 0.28f, -0.21f, 4.5f, 4.36f},
                                       {7.f, 0.42f, 0.05f, 4.62f, 4.11f},
                                       {11.f, 0.38f, 0.04f, 4.71f, 4.09f},
                                       {15.f, -0.1f, 0.21f, 4.89f, 4.15f},
                                       {19.f, -0.46f, 0.13f, 4.8f, 4.2f},
                                       {22.f, -0.4f, 0.24f, 4.32f, 3.83f},
                                       {25.f, -0.49f, 0.4f, 4.27f, 3.6f},
                                       {27.f, -0.53f, 0.04f, 3.72f, 2.41f},
                                       {28.4f, -0.69f, -0.03f, 2.33f, 1.8f},
                                       {29.85f, -0.7f, 0.f, 1.67f, 1.44f}};
    constexpr auto hiddenAbove = 24.25f;

    auto [y, x, z, halfWidth, halfDepth] = alongTable(rows, share);
    auto t = fullTurn * around;
    auto sine = std::sin(t);
    auto cosine = std::cos(t);
    auto front = std::max(0.f, cosine);
    auto back = std::max(0.f, -cosine);

    auto pleat = 18.f * t + 0.48f * std::sin(6.f * t + 0.16f * y) + 0.09f * y;
    auto folds = 0.217f * std::cos(pleat) + 0.134f * std::cos(11.f * t - 0.1f * y)
                 + 0.223f * std::sin(t * 6.f)
                 + 0.086f * std::cos(29.f * t + y * 0.08f);
    auto ankle = bump((sine + 0.6f) * 3.f) * back * bump((y - 2.3f) * 0.39f);
    auto knee = bump((sine - 0.5f) * 3.4f) * front * bump((y - 10.f) * 0.21f);
    auto toe = bump((sine - 0.04f) * 3.6f) * front;
    auto underMantle = 1.f - 0.398f * std::clamp((y - 4.f) / 7.f, 0.f, 1.f);
    auto hem = toe * 0.95f + ankle * 2.f + 0.33f * std::abs(std::sin(5.f * t));

    return {{x + (halfWidth + folds) * sine * underMantle,
             std::min(y, hiddenAbove) + std::exp(-0.93f * y) * hem,
             z + (halfDepth + folds) * cosine * underMantle - ankle * 1.86f
                 + knee * 0.69f},
            0.79f + folds * 0.51f - 0.21f * std::exp(-y)};
}

// At an angle from the front to the right, and from the hem at 0 to the shoulders.
SkinPoint mantleAt(float share, float t)
{
    // The middle, and the half width and depth.
    static const auto rows = Table<4> {{0.08f, 0.16f, 4.82f, 4.39f},
                                       {-0.07f, 0.28f, 4.81f, 4.64f},
                                       {-0.38f, 0.47f, 4.86f, 4.39f},
                                       {-0.54f, 0.29f, 4.95f, 4.27f},
                                       {-0.57f, 0.29f, 4.98f, 4.08f},
                                       {-0.53f, 0.24f, 4.61f, 3.69f},
                                       {-0.47f, 0.08f, 4.03f, 3.14f},
                                       {-0.54f, -0.01f, 2.31f, 2.12f}};

    auto sine = std::sin(t);
    auto cosine = std::cos(t);
    auto front = std::max(0.f, cosine);
    auto back = std::max(0.f, -cosine);

    auto hem = 6.38f + 2.495f * sine + 0.351f * front
               + 1.11f * std::sin(3.f * t + 0.44f) + 0.46f * std::sin(7.f * t - 0.5f)
               + 0.217f * std::sin(13.f * t) + back * 3.64f
               - 1.389f * bump((sine + 0.67f) / 0.131f) * front;
    auto y = std::lerp(hem, 27.49f - 1.39f * sine + 0.81f * back, share);
    auto [x, z, halfWidth, halfDepth] = alongTable(rows, (y - 5.f) / 23.56f);

    auto phase = 8.f * t - 0.27f * y + 1.9f * std::sin(t + 1.8f);
    auto gather = std::sin(phase) + 0.45f * std::cos(phase * 2.05f + 0.77f)
                  + 0.35f * std::sin(t * 17.f - 0.42f * y);
    auto chest = bump((y - 23.f) * 0.2f) * front;
    auto shoulder = bump((y - 26.f) * 0.41f);

    auto diagonal = y - 4.17f * sine + 1.23f * sine * sine;
    auto fan = std::sin(diagonal * 1.83f + 1.45f)
               + 0.23f * std::cos(diagonal * 3.66f + 0.4f);
    auto backFold = std::sin((y + 3.2f * back + 1.7f * sine) * 1.31f);

    auto neckline = y - (19.537f + 8.24f * sine + 1.463f * sine * sine);
    auto neckFold =
        bump((neckline + 0.51f) * 0.52f) - 0.72f * bump((neckline - 0.88f) * 0.684f);
    auto seam =
        bump((neckline + 3.89f) * 0.45f) - 0.683f * bump((neckline + 2.55f) * 0.65f);
    auto ridge = bump((sine - 0.31f - 0.033f * (y - 12.f)) / 0.145f)
                 * bump((y - 15.f) * 0.244f);

    auto groove = sine - 0.099f - 0.029f * (y - 14.f);
    auto shawl = front * bump((y - 16.298f) / 9.27f);
    auto tuck = shawl
                * (bump((groove - 0.147f) / 0.124f)
                   - 0.571f * bump((groove - 0.025f) / 0.066f));
    auto corner = front * bump((y - 12.2f) / 4.86f) * bump((sine - 0.684f) / 0.267f);
    auto edge = 0.189f * std::sin((sine + 0.017f * y) * 32.1f)
                + 0.263f * std::cos(6.f * t - 1.149f * y);

    auto ribs = 0.32f * gather * (1.f - 0.74f * share)
                + chest * (0.182f * fan + 0.144f * std::cos(diagonal * 1.4f))
                + 0.52f * back * backFold
                + front * (0.56f * neckFold + 0.41f * seam + 0.614f * ridge);
    auto ripple =
        0.142f * std::cos(3.f * phase) + 0.241f * std::sin(9.f * t - 1.01f * y);
    auto thickness = 0.22f + shoulder * 0.23f + 0.18f * std::exp(-share * 7.f)
                     - 0.87f * std::exp((share - 1.f) * 36.f) + 0.316f * tuck
                     + 0.257f * corner * edge;

    auto light = 0.972f + 0.516f * ribs + 0.159f * ripple + 0.21f * tuck
                 - 0.248f * std::exp(-share * 11.f)
                 - 0.38f * bump((neckline - 0.82f) * 1.6f) * front
                 - 0.183f * shawl * bump(groove / 0.073f);

    return {{x + (halfWidth + thickness + ribs + 0.26f * ripple) * sine,
             y,
             z + (halfDepth + thickness + ribs + 0.21f * ripple) * cosine},
            std::max(0.17f, light)};
}

void addMantle(Sculptor& statue)
{
    constexpr auto rows = 18;

    auto cloth =
        Loft {.pointsPerRow = clothSides, .rowsAreRings = true, .hasCaps = true};

    auto addClothRow = [&](float share, float brightness)
    {
        statue.addRow(cloth,
                      [&](float around)
                      {
                          auto point = mantleAt(share, fullTurn * around);
                          point.light = point.light * brightness;
                          return point;
                      });
    };

    auto underHem = [&](float around)
    {
        constexpr auto inwards = 0.76f;
        auto [at, light] = mantleAt(0.f, fullTurn * around);
        return SkinPoint {{at.x * inwards, at.y + 0.45f, at.z * inwards}, 0.44f};
    };

    auto aroundNeck = [&](float around)
    {
        auto t = fullTurn * around;
        return SkinPoint {{-0.67f + 1.39f * std::sin(t),
                           27.19f + 0.12f * std::sin(3.f * t),
                           -0.3f + 1.19f * std::cos(t)},
                          0.68f};
    };

    // Rows given twice are edges.
    statue.addRow(cloth, underHem);
    addClothRow(0.f, 1.f);

    for (auto row = 0; row <= rows; ++row)
        addClothRow((float) row / rows, 1.f);

    addClothRow(1.f, 0.87f);
    statue.addRow(cloth, aroundNeck);
    statue.add(std::move(cloth));
}

// Raised edges and folds that climb the mantle.
void addLongFolds(Sculptor& statue)
{
    struct Fold
    {
        // Angles as the mantle's.
        float low = 0.f;
        float high = 0.f;

        bool isFromHem = false;
    };

    constexpr auto steps = 20;

    for (auto& [low, high, isFromHem]: {Fold {-0.23f, 1.1f, true},
                                        Fold {-1.65f, 0.77f},
                                        Fold {-1.36f, 0.85f},
                                        Fold {-1.044f, 0.928f},
                                        Fold {1.34f, 0.94f}})
    {
        // Starts behind the cloth, out of sight below the hem.
        constexpr auto aboveHem = 0.03f;
        auto lowest = isFromHem ? aboveHem : 0.178f + 0.105f * (low + 1.65f);
        auto highest = isFromHem ? 1.f : 0.991f;
        auto widening = isFromHem ? 1.f : 1.55f;
        auto fold = Tube {.rows = 12, .light = 0.997f};

        for (auto step = 0; step <= steps; ++step)
        {
            auto t = (float) step / steps;
            auto [at, light] = mantleAt(std::lerp(lowest, highest, t),
                                        std::lerp(low, high, std::pow(t, 1.37f)));
            auto swelling = std::sin(t * fullTurn * 0.5f);

            fold.path.add({at.x * 0.979f,
                           at.y,
                           at.z * 0.978f,
                           (0.021f + 0.28f * swelling) * widening,
                           0.075f + 0.163f * swelling});
        }

        statue.addTube(fold);
    }
}

void addCollar(Sculptor& statue)
{
    for (auto index = 0; index < 3; ++index)
    {
        auto step = (float) index;
        auto y = 26.76f - step * 0.39f;

        statue.addTube(
            {.path = {roundAt(-4.41f, y + 1.22f, 1.83f, 0.19f),
                      roundAt(-3.57f, y + 0.55f, 2.15f, 0.27f),
                      roundAt(-2.47f, y + 0.39f, 2.3f, 0.21f),
                      roundAt(-0.38f, y + 0.35f, 2.06f + step * 0.32f, 0.16f),
                      roundAt(1.61f, y + 0.13f, 1.99f + step * 0.26f, 0.18f),
                      roundAt(2.84f, y - 0.37f, 1.01f, 0.12f)},
             .sides = 4,
             .rows = 5,
             .light = 0.89f + step * 0.052f});
    }
}

void addFeet(Sculptor& statue)
{
    statue.addBall({0.43f, 0.51f, 3.89f}, {1.26f, 0.57f, 1.48f});
    statue.addBall({0.43f, 0.139f, 4.121f}, {1.238f, 0.173f, 1.431f});
    statue.addBall({-2.22f, 1.44f, -4.27f}, {1.11f, 1.17f, 1.81f});

    statue.addTube({.path = {roundAt(-0.568f, 0.343f, 4.414f, 0.102f),
                             roundAt(-0.308f, 0.794f, 4.419f, 0.122f),
                             roundAt(0.474f, 1.034f, 4.399f, 0.124f),
                             roundAt(1.211f, 0.742f, 4.354f, 0.114f),
                             roundAt(1.433f, 0.356f, 4.208f, 0.104f)},
                    .rows = 5,
                    .light = 0.84f});
}
} // namespace LibertyRobe

void addLibertyFigure(Landmark& landmark)
{
    auto statue = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::body};

    statue.addSkin(LibertyRobe::clothSides, 11, LibertyRobe::tunicAt);
    statue.addTube({.path = {{-0.64f, 25.1f, -0.21f, 2.84f, 2.28f},
                             {-0.69f, 27.42f, -0.38f, 1.95f, 1.83f},
                             {-0.72f, 28.76f, -0.46f, 1.41f, 1.28f},
                             {-0.69f, 29.94f, -0.39f, 1.32f, 1.19f}},
                    .sides = 12,
                    .rows = 4,
                    .light = 0.77f});
    LibertyRobe::addMantle(statue);
    LibertyRobe::addLongFolds(statue);
    LibertyRobe::addCollar(statue);
    LibertyRobe::addFeet(statue);
    addLibertyHead(landmark);
    addLibertyCrown(landmark);
    addLibertyTorch(landmark);
    addLibertyTablet(landmark);
}
} // namespace blendiny::Landmarks
