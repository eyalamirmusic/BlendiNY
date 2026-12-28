#include "LibertyFigure.h"

#include <utility>

// The formulas and the sizes are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace LibertyCrown
{
using namespace LibertySculpt;

constexpr auto glass = Shapes::SrgbColour {0x24, 0x38, 0x37};
constexpr auto ringSides = 40;

// From the front to the last window on either side.
constexpr auto windowsReach = 1.94f;

// The whole crown leans back. The turn is from its front to its right.
Vec3 leaning(float turn, float height, float radius)
{
    constexpr auto lean = 0.098f;
    static const auto sine = std::sin(lean);
    static const auto cosine = std::cos(lean);

    auto forwards = std::cos(turn) * radius;

    return {std::sin(turn) * radius,
            height * cosine - forwards * sine,
            height * sine + forwards * cosine};
}

PathPoint barAt(float turn, float height, float radius, float thickness)
{
    auto [x, y, z] = leaning(turn, height, radius);
    return roundAt(x, y, z, thickness);
}

void addBands(Sculptor& crown)
{
    struct Band
    {
        float low = 0.f;
        float lowRadius = 0.f;
        float high = 0.f;
        float highRadius = 0.f;
        bool isGlass = false;
    };

    auto windows = Sculptor {crown.solids, crown.place, glass};
    auto bands =
        Loft {.pointsPerRow = ringSides, .rowsAreRings = true, .hasCaps = true};

    for (auto& [low, lowRadius, high, highRadius, isGlass]:
         {Band {-0.177f, 1.68f, 0.064f, 1.872f},
          Band {0.064f, 1.926f, 0.182f, 1.982f},
          Band {0.182f, 1.885f, 0.868f, 2.025f, true},
          Band {0.868f, 2.109f, 1.038f, 2.099f},
          Band {1.038f, 1.51f, 1.259f, 0.89f}})
    {
        auto& sculptor = isGlass ? windows : crown;

        // The levels between two bands are flat, with sharp edges.
        for (auto [height, radius]: {std::pair {low, lowRadius},
                                     std::pair {low, lowRadius},
                                     std::pair {high, highRadius},
                                     std::pair {high, highRadius}})
            sculptor.addRow(
                bands,
                [&](float around)
                { return SkinPoint {leaning(fullTurn * around, height, radius)}; });
    }

    crown.add(std::move(bands));
}

// Covers the glass behind the last windows.
void addBack(Sculptor& crown)
{
    constexpr auto sidesBehind = 30;
    constexpr auto sidesInFront = ringSides - sidesBehind;

    crown.addSkin(
        ringSides,
        1,
        [](float share, float around)
        {
            constexpr auto insideTheGlass = 1.5f;
            constexpr auto reachBehind = fullTurn - 2.f * windowsReach;

            auto side = (int) std::lround(around * ringSides);
            auto isBehind = side <= sidesBehind;
            auto turn =
                isBehind ? windowsReach + reachBehind * (float) side / sidesBehind
                         : windowsReach
                               * (2.f * (float) (side - sidesBehind) / sidesInFront
                                  - 1.f);
            auto radius = isBehind ? 1.923f + 0.165f * share : insideTheGlass;

            return SkinPoint {leaning(turn, 0.15f + share * 0.77f, radius), 0.82f};
        });
}

void addWindowFrames(Sculptor& crown)
{
    constexpr auto numWindows = 25;
    constexpr auto archSteps = 5;
    constexpr auto width = 2.f * windowsReach / numWindows;

    for (auto index = 0; index <= numWindows; ++index)
    {
        auto turn = (float) index * width - windowsReach;

        crown.addTube({.path = {barAt(turn, 0.14f, 1.914f, 0.045f),
                                barAt(turn, 0.69f, 2.019f, 0.054f),
                                barAt(turn, 0.88f, 2.035f, 0.086f)},
                       .sides = 4,
                       .rows = 2,
                       .light = 1.04f,
                       .guide = leaning(turn, 0.f, 1.f)});

        if (index == numWindows)
            break;

        auto arch = Tube {.sides = 4,
                          .rows = archSteps,
                          .guide = leaning(turn + 0.5f * width, 0.f, 1.f)};

        for (auto step = 0; step <= archSteps; ++step)
        {
            auto share = (float) step / archSteps;
            arch.path.add(barAt(turn + share * width,
                                0.703f + 0.128f * std::sin(fullTurn * 0.5f * share),
                                2.037f,
                                0.047f));
        }

        crown.addTube(arch);
    }
}

void addRays(Sculptor& crown)
{
    for (auto index = -3; index <= 3; ++index)
    {
        auto step = (float) index;
        auto turn = step * 0.504f;
        auto length = 2.728f + 0.118f * std::abs(step);
        auto root = Vec3 {1.851f * std::sin(turn),
                          0.785f + 0.106f * std::cos(turn),
                          0.176f + 1.744f * std::cos(turn)};
        auto towards =
            Vec3 {std::sin(turn), std::cos(turn), 0.41f - 0.041f * step * step};

        auto rayAt = [&](float share, float halfWidth, float halfDepth)
        {
            auto [x, y, z] = root + towards * (share * length);
            return PathPoint {x, y, z, halfWidth, halfDepth};
        };

        crown.addTube({.path = {rayAt(0.f, 0.211f, 0.123f),
                                rayAt(0.109f, 0.206f, 0.118f),
                                rayAt(1.f, 0.007f, 0.009f)},
                       .sides = 4,
                       .rows = 4,
                       .light = 0.977f});
    }
}
} // namespace LibertyCrown

void addLibertyCrown(Landmark& landmark)
{
    auto head = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::head};
    auto crown = LibertySculpt::Sculptor {
        landmark.solids, {head.placed({0.f, 32.21f, -0.22f}), head.place.turn}};

    LibertyCrown::addBands(crown);
    LibertyCrown::addBack(crown);
    LibertyCrown::addWindowFrames(crown);
    LibertyCrown::addRays(crown);
}
} // namespace blendiny::Landmarks
