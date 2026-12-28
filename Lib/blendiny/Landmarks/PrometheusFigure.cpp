#include "GoldCasting.h"
#include "RockefellerGardens.h"

#include <cmath>
#include <utility>

// From districts/rockefeller.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. Paul Manship's figure flies to his right, with
// the fire in the hand behind his head.
namespace blendiny::Landmarks::RockefellerGardens
{
namespace
{
using GoldCasting::Lump;
using GoldCasting::Section;
using GoldCasting::Vec3;

struct FigureCaster
{
    void addLimb(const eacp::Vector<Section>& sections, int sides)
    {
        GoldCasting::addGold(solids, GoldCasting::limb(sections, sides));
    }

    void addLump(const Lump& shape)
    {
        GoldCasting::addGold(solids, GoldCasting::lump(shape));
    }

    void addTorso()
    {
        addLimb({{{0.051f, 3.139f, -0.013f}, 0.183f},
                 {{0.208f, 3.298f, 0.016f}, 0.471f, 0.436f},
                 {{0.513f, 3.487f, 0.106f}, 0.395f, 0.381f},
                 {{0.789f, 3.704f, 0.162f}, 0.339f, 0.316f},
                 {{0.968f, 3.857f, 0.188f}, 0.391f, 0.344f},
                 {{1.128f, 4.066f, 0.134f}, 0.475f, 0.367f},
                 {{1.287f, 4.187f, 0.107f}, 0.516f, 0.359f},
                 {{1.417f, 4.284f, 0.073f}, 0.48f, 0.304f},
                 {{1.509f, 4.327f, 0.096f}, 0.32f, 0.269f},
                 {{1.645f, 4.389f, 0.118f}, 0.192f, 0.182f},
                 {{1.738f, 4.491f, 0.132f}, 0.16f, 0.151f}},
                17);

        addLump({{1.015f, 4.398f, 0.323f}, {1.336f, 4.126f, 0.422f}, 0.16f, 0.11f});
        addLump(
            {{1.222f, 4.047f, 0.414f}, {1.565f, 4.094f, 0.299f}, 0.118f, 0.137f});
        addLump(
            {{0.787f, 3.781f, 0.424f}, {1.022f, 4.071f, 0.425f}, 0.071f, 0.102f});
        addLump(
            {{0.917f, 3.647f, 0.408f}, {1.199f, 3.907f, 0.419f}, 0.081f, 0.103f});
    }

    void addLegs()
    {
        constexpr auto sides = 13;

        addLimb({{{0.428f, 3.46f, 0.111f}, 0.231f},
                 {{0.224f, 3.387f, 0.214f}, 0.344f, 0.333f},
                 {{-0.043f, 3.365f, 0.348f}, 0.324f, 0.316f},
                 {{-0.492f, 3.302f, 0.433f}, 0.264f, 0.281f},
                 {{-0.761f, 3.282f, 0.481f}, 0.194f, 0.227f},
                 {{-0.916f, 3.291f, 0.509f}, 0.171f, 0.215f},
                 {{-1.057f, 3.361f, 0.536f}, 0.163f, 0.176f},
                 {{-1.316f, 3.457f, 0.558f}, 0.186f, 0.175f},
                 {{-1.603f, 3.539f, 0.566f}, 0.166f, 0.149f},
                 {{-2.007f, 3.596f, 0.551f}, 0.099f, 0.099f},
                 {{-2.142f, 3.614f, 0.564f}, 0.096f},
                 {{-2.269f, 3.62f, 0.589f}, 0.121f, 0.137f},
                 {{-2.34f, 3.651f, 0.592f}, 0.081f, 0.125f}},
                sides);

        addLimb({{{0.278f, 3.326f, -0.115f}, 0.208f},
                 {{0.36f, 3.109f, -0.041f}, 0.346f, 0.289f},
                 {{0.402f, 2.764f, 0.062f}, 0.292f, 0.267f},
                 {{0.412f, 2.427f, 0.074f}, 0.231f, 0.234f},
                 {{0.392f, 2.266f, 0.088f}, 0.191f, 0.221f},
                 {{0.298f, 2.154f, 0.123f}, 0.168f, 0.188f},
                 {{0.107f, 2.163f, 0.136f}, 0.168f},
                 {{-0.226f, 2.191f, 0.174f}, 0.181f},
                 {{-0.523f, 2.239f, 0.199f}, 0.127f},
                 {{-0.661f, 2.226f, 0.213f}, 0.093f},
                 {{-0.784f, 2.221f, 0.221f}, 0.103f}},
                sides);

        addLimb({{{-0.799f, 2.347f, 0.214f}, 0.109f},
                 {{-0.776f, 2.245f, 0.21f}, 0.136f},
                 {{-0.719f, 2.069f, 0.244f}, 0.11f},
                 {{-0.723f, 1.967f, 0.254f}, 0.139f},
                 {{-0.68f, 1.799f, 0.266f}, 0.071f, 0.106f}},
                11);
    }

    void addArms()
    {
        constexpr auto sides = 12;

        addLimb({{{1.335f, 4.321f, 0.098f}, 0.156f},
                 {{1.161f, 4.429f, 0.124f}, 0.251f},
                 {{0.953f, 4.49f, 0.199f}, 0.204f},
                 {{0.702f, 4.467f, 0.292f}, 0.164f},
                 {{0.493f, 4.443f, 0.337f}, 0.123f},
                 {{0.378f, 4.466f, 0.368f}, 0.114f},
                 {{0.46f, 4.579f, 0.438f}, 0.122f},
                 {{0.59f, 4.706f, 0.486f}, 0.141f},
                 {{0.737f, 4.847f, 0.524f}, 0.108f},
                 {{0.886f, 4.996f, 0.557f}, 0.082f},
                 {{0.921f, 5.112f, 0.543f}, 0.124f},
                 {{0.916f, 5.219f, 0.562f}, 0.117f},
                 {{0.928f, 5.265f, 0.561f}, 0.071f}},
                sides);

        addLimb({{{1.41f, 4.136f, -0.046f}, 0.147f},
                 {{1.597f, 4.094f, -0.097f}, 0.226f},
                 {{1.819f, 4.009f, -0.107f}, 0.172f},
                 {{2.001f, 3.953f, -0.093f}, 0.161f},
                 {{2.129f, 3.92f, -0.088f}, 0.143f},
                 {{2.231f, 3.93f, -0.06f}, 0.126f},
                 {{2.482f, 3.981f, -0.029f}, 0.144f},
                 {{2.732f, 4.039f, -0.004f}, 0.111f},
                 {{2.923f, 4.079f, 0.046f}, 0.083f},
                 {{3.027f, 4.133f, 0.049f}, 0.113f},
                 {{3.118f, 4.218f, 0.076f}, 0.096f},
                 {{3.176f, 4.259f, 0.061f}, 0.071f}},
                sides);
    }

    void addFingers()
    {
        for (auto index = 0; index < 4; ++index)
        {
            auto finger = (float) index;
            auto y = finger * 0.043f;

            addLimb({{{3.083f, 4.109f + y, 0.059f}, 0.034f},
                     {{3.193f, 4.178f + y, 0.063f}, 0.031f},
                     {{3.277f, 4.194f + y, 0.061f}, 0.029f},
                     {{3.352f - finger * 0.008f, 4.202f + y, 0.052f}, 0.019f}},
                    6);
            addLimb({{{0.816f + finger * 0.056f, 5.134f, 0.586f}, 0.042f},
                     {{0.804f + finger * 0.063f, 5.241f, 0.646f}, 0.037f},
                     {{0.819f + finger * 0.057f, 5.331f, 0.635f}, 0.03f},
                     {{0.814f + finger * 0.063f, 5.347f, 0.583f}, 0.021f}},
                    6);
        }

        addLump(
            {{3.009f, 4.121f, 0.118f}, {3.211f, 4.123f, 0.172f}, 0.035f, 0.035f});
        addLump({{0.976f, 5.104f, 0.61f}, {0.886f, 5.263f, 0.661f}, 0.037f, 0.037f});
    }

    void addFire()
    {
        for (auto index = 0; index < 7; ++index)
        {
            auto tongue = (float) index;
            auto x = 0.772f + tongue * 0.057f;
            auto z = 0.544f + 0.067f * std::sin(tongue * 1.72f);
            auto height = 0.298f + 0.08f * std::cos(tongue * 2.34f);

            addLimb({{{x, 5.183f, z}, 0.032f},
                     {{x - 0.003f, 5.323f, z}, 0.094f},
                     {{x - 0.011f, 5.379f, z}, 0.081f},
                     {{x - 0.112f, 5.373f + height * 0.41f, z}, 0.053f},
                     {{x - 0.219f, 5.303f + height * 0.67f, z + 0.053f}, 0.038f},
                     {{x - 0.264f, 5.306f + height, z + 0.039f}, 0.005f}},
                    7);
        }
    }

    // From the head's own space, where the face looks along z.
    static Vec3 inHead(const Vec3& point)
    {
        auto [x, y, z] = point;
        return {1.82f + x * 0.908f + y * 0.396f + 0.041f * z,
                4.689f - x * 0.409f + y * 0.883f - z * 0.188f,
                0.246f + y * 0.214f + z * 0.969f};
    }

    void addHeadLimb(eacp::Vector<Section> sections, int sides)
    {
        for (auto& section: sections)
            section.middle = inHead(section.middle);

        addLimb(sections, sides);
    }

    void addHeadLump(const Lump& shape)
    {
        addLump({inHead(shape.from), inHead(shape.to), shape.width, shape.depth});
    }

    void addHead()
    {
        addHeadLimb({{{0.f, -0.378f, 0.162f}, 0.097f, 0.116f},
                     {{0.f, -0.308f, 0.145f}, 0.194f, 0.173f},
                     {{0.f, -0.221f, 0.084f}, 0.245f, 0.225f},
                     {{0.f, -0.087f, 0.045f}, 0.286f, 0.274f},
                     {{0.f, 0.022f, 0.016f}, 0.298f, 0.294f},
                     {{0.f, 0.121f, -0.011f}, 0.301f, 0.312f},
                     {{0.f, 0.207f, -0.017f}, 0.277f, 0.285f},
                     {{0.f, 0.274f, -0.011f}, 0.194f, 0.208f},
                     {{0.f, 0.309f, -0.013f}, 0.041f, 0.056f}},
                    16);

        // The nose and the lips.
        addHeadLimb({{{0.f, 0.062f, 0.298f}, 0.036f},
                     {{-0.012f, 0.007f, 0.324f}, 0.029f},
                     {{-0.011f, -0.115f, 0.365f}, 0.054f},
                     {{-0.024f, -0.144f, 0.337f}, 0.052f},
                     {{0.f, -0.163f, 0.298f}, 0.021f}},
                    8);
        addHeadLump(
            {{-0.084f, -0.207f, 0.308f}, {0.062f, -0.204f, 0.304f}, 0.017f, 0.026f});
        addHeadLump(
            {{-0.067f, -0.233f, 0.305f}, {0.047f, -0.232f, 0.302f}, 0.017f, 0.019f});

        for (auto side: {-1.f, 1.f})
            addHalfOfFace(side);
    }

    void addHalfOfFace(float side)
    {
        constexpr auto numLocks = 7;

        addHeadLimb({{{side * 0.024f, 0.014f, 0.313f}, 0.023f},
                     {{side * 0.108f, 0.033f, 0.289f}, 0.039f},
                     {{side * 0.178f, 0.046f, 0.251f}, 0.031f},
                     {{side * 0.224f, 0.048f, 0.202f}, 0.01f}},
                    8);
        addHeadLump({{side * 0.038f, -0.035f, 0.309f},
                     {side * 0.165f, -0.01f, 0.264f},
                     0.019f,
                     0.025f});
        addHeadLump({{side * 0.258f, -0.128f, 0.006f},
                     {side * 0.305f, 0.007f, 0.012f},
                     0.062f,
                     0.046f});
        addHeadLump({{side * 0.194f, -0.064f, 0.237f},
                     {side * 0.128f, -0.177f, 0.26f},
                     0.047f,
                     0.043f});

        for (auto index = 0; index < numLocks; ++index)
            addLock(side, (float) index / (float) (numLocks - 1));
    }

    // Swept back from the forehead, the last ones over the ears.
    void addLock(float side, float t)
    {
        auto x = 0.018f + 0.235f * t;
        auto squared = t * t;

        addHeadLimb(
            {{{side * x, 0.127f - 0.061f * t, 0.29f - 0.134f * squared}, 0.014f},
             {{side * (x + 0.02f), 0.218f - 0.099f * t, 0.257f - 0.089f * squared},
              0.059f},
             {{side * (x + 0.058f), 0.312f - 0.161f * t, 0.123f - 0.072f * t},
              0.069f},
             {{side * (x + 0.046f), 0.341f - 0.199f * t, -0.068f}, 0.056f},
             {{side * (x + 0.004f), 0.254f - 0.274f * t, -0.221f + 0.103f * t},
              0.039f},
             {{side * (x - 0.031f), 0.153f - 0.255f * t, -0.273f + 0.076f * t},
              0.012f}},
            7);
    }

    struct Scarf
    {
        Vec3 start {};
        float width = 0.f;
        float reach = 0.f;
        bool blowsUp = false;
    };

    void addScarf(const Scarf& scarf)
    {
        constexpr auto rows = 18;
        constexpr auto cuts = 14;

        auto loft = Loft {.pointsPerRow = cuts + 1, .isTwoSided = true};

        for (auto row = 0; row <= rows; ++row)
            for (auto cut = 0; cut <= cuts; ++cut)
                loft.points.add({.at = onScarf(scarf,
                                               (float) row / (float) rows,
                                               (float) cut / (float) cuts - 0.5f)});

        GoldCasting::addGold(solids, std::move(loft));
    }

    // `t` is along the scarf and `across` from one hem to the other.
    static Vec3 onScarf(const Scarf& scarf, float t, float across)
    {
        auto loose = t * t * t;
        auto curl = across * 9.09f + 0.317f;
        auto lift = scarf.blowsUp ? 0.251f * t * t : 0.142f * std::sin(3.4f * t);

        return scarf.start
               + Vec3 {
                   -scarf.reach * t + 0.097f * std::sin(t * 3.67f)
                       + 0.186f * loose * std::cos(curl),
                   std::sin(t * 5.775f) * 0.129f - 0.127f * t
                       + across * scarf.width * (1.f - 0.57f * loose)
                       + loose * 0.19f * std::sin(curl) + lift,
                   0.241f * std::sin(t * 3.621f) + 0.036f * std::cos(28.f * across)
                       + 0.056f * std::cos(curl)
                       + loose
                             * (0.178f * std::cos(curl) - 0.199f * std::sin(curl))};
    }

    void addScarves()
    {
        addScarf({{0.667f, 3.878f, 0.082f}, 0.232f, 1.731f, true});
        addScarf({{0.611f, 2.971f, 0.457f}, 0.386f, 2.794f, false});
        addLimb({{{0.442f, 3.741f, 0.295f}, 0.043f},
                 {{0.581f, 3.612f, 0.447f}, 0.057f},
                 {{0.648f, 3.471f, 0.449f}, 0.053f},
                 {{0.688f, 3.31f, 0.346f}, 0.04f}},
                8);
    }

    eacp::Vector<Solid>& solids;
};
} // namespace

void addPrometheusFigure(eacp::Vector<Solid>& solids)
{
    auto caster = FigureCaster {solids};
    caster.addTorso();
    caster.addLegs();
    caster.addArms();
    caster.addFingers();
    caster.addFire();
    caster.addHead();
    caster.addScarves();
}
} // namespace blendiny::Landmarks::RockefellerGardens
