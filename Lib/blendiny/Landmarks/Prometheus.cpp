#include "GoldCasting.h"
#include "RockefellerGardens.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <cmath>
#include <initializer_list>
#include <utility>

// From districts/rockefeller.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::RockefellerGardens
{
namespace
{
using GoldCasting::Vec3;
using Shapes::SrgbColour;

constexpr auto redGranite = SrgbColour {0x79, 0x50, 0x4a};
constexpr auto redCoping = SrgbColour {0x54, 0x3b, 0x34};
constexpr auto basinStone = SrgbColour {0xa9, 0xa1, 0x9a};
constexpr auto poolWater = SrgbColour {0x3e, 0x58, 0x5e};
constexpr auto evergreen = SrgbColour {0x3c, 0x58, 0x36};

// The ring of the zodiac leans back by this many radians.
constexpr auto ringSlope = 0.535f;
constexpr auto ringMiddle = Vec3 {0.f, 2.289f, -0.237f};

// On the ring: radians from its front, metres along its axis, and from that.
Vec3 onRing(float turn, float along, float radius)
{
    auto cosine = std::cos(ringSlope);
    auto sine = std::sin(ringSlope);
    auto front = radius * std::cos(turn);

    return ringMiddle
           + Vec3 {radius * std::sin(turn),
                   along * cosine - front * sine,
                   along * sine + front * cosine};
}

Loft zodiacRing()
{
    constexpr auto sides = 56;

    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true};

    // Radius and place along the axis, round the ring's section.
    constexpr float section[][2] = {{1.932f, -0.209f},
                                    {2.017f, -0.209f},
                                    {2.042f, -0.186f},
                                    {2.042f, -0.145f},
                                    {2.009f, -0.127f},
                                    {2.009f, 0.139f},
                                    {2.041f, 0.151f},
                                    {2.041f, 0.188f},
                                    {2.015f, 0.211f},
                                    {1.949f, 0.211f},
                                    {1.928f, 0.176f},
                                    {1.932f, -0.209f}};

    for (auto& [radius, along]: section)
        for (auto side = 0; side < sides; ++side)
            loft.points.add({.at = onRing(eacp::Maths::radians(360.f) * (float) side
                                              / (float) sides,
                                          along,
                                          radius)});

    return loft;
}

// A sign of the zodiac: a line from point to point, right and up in small units.
struct Stroke
{
    float across = 0.f;
    float up = 0.f;
};

const std::array<eacp::Vector<Stroke>, 12>& zodiacSigns()
{
    static const auto signs = std::array<eacp::Vector<Stroke>, 12> {{
        {{-2, 0}, {-3, 2}, {-2, 3}, {0, 2}, {0, -3}, {0, 2}, {2, 3}, {3, 2}, {2, 0}},
        {{-3, 3},
         {-2, 2},
         {0, 1},
         {2, 2},
         {3, 3},
         {2, 2},
         {0, 1},
         {-2, 0},
         {-2, -2},
         {0, -3},
         {2, -2},
         {2, 0},
         {0, 1}},
        {{-3, 3},
         {-1, 2},
         {-1, -2},
         {-3, -3},
         {-1, -2},
         {1, -2},
         {3, -3},
         {1, -2},
         {1, 2},
         {3, 3},
         {1, 2},
         {-1, 2}},
        {{-3, -1}, {-2, 1}, {1, 2}, {3, 2}, {1, 2}, {0, 1}, {1, 0}, {2, 1}, {1, 2}},
        {{-2, -2},
         {-3, 0},
         {-1, 1},
         {0, 0},
         {-1, 2},
         {0, 3},
         {2, 2},
         {1, -1},
         {2, -2},
         {3, -1}},
        {{-3, 2},
         {-2, 1},
         {-2, -1},
         {-2, 1},
         {-1, 2},
         {0, 1},
         {0, -1},
         {0, 1},
         {1, 2},
         {2, 1},
         {2, -2},
         {3, -3}},
        {{-3, -2},
         {3, -2},
         {3, 0},
         {1, 0},
         {2, 2},
         {0, 3},
         {-2, 2},
         {-1, 0},
         {-3, 0}},
        {{-3, 2},
         {-2, 1},
         {-2, -2},
         {-2, 1},
         {-1, 2},
         {0, 1},
         {0, -2},
         {0, 1},
         {1, 2},
         {2, 1},
         {2, -2},
         {3, -1}},
        {{-3, -3},
         {3, 3},
         {1, 3},
         {3, 3},
         {3, 1},
         {3, 3},
         {-1, -1},
         {-2, 1},
         {0, -2}},
        {{-3, 2},
         {-2, 2},
         {-1, -2},
         {0, 2},
         {1, 2},
         {2, 1},
         {2, -2},
         {0, -3},
         {-1, -2},
         {1, 0},
         {3, 0},
         {3, -1},
         {1, -2}},
        {{-3, 1},
         {-2, 2},
         {0, 1},
         {1, 2},
         {3, 1},
         {3, -1},
         {1, 0},
         {0, -1},
         {-2, 0},
         {-3, -1}},
        {{-2, 3},
         {-1, 1},
         {-1, -1},
         {-2, -3},
         {-1, -1},
         {-1, 0},
         {1, 0},
         {1, -1},
         {2, -3},
         {1, -1},
         {1, 1},
         {2, 3}},
    }};

    return signs;
}

struct GardenSculptor
{
    void addBox(const Vec3& middle, const Vec3& size, SrgbColour colour)
    {
        solids.add({.shape = box(middle, size), .colour = colour});
    }

    void addGoldBar(const Vec3& from, const Vec3& to, float thickness)
    {
        solids.add({.shape = Beam {from, to, thickness},
                    .colour = GoldCasting::gold,
                    .isMetal = true});
    }

    void addWall()
    {
        addBox({0.f, 2.638f, -2.51f}, {16.842f, 5.264f, 0.183f}, redGranite);
        addBox({0.f, 5.298f, -2.437f}, {16.921f, 0.063f, 0.378f}, redCoping);
    }

    void addBasin()
    {
        addBox({0.f, 0.17f, -0.107f}, {9.954f, 0.339f, 4.548f}, granite);
        addBox({0.f, 0.341f, -0.218f}, {9.72f, 0.272f, 4.183f}, basinStone);
        addBox({0.f, 0.496f, -0.383f}, {9.517f, 0.097f, 3.856f}, poolWater);
        addBox({0.f, 0.206f, 2.071f}, {9.861f, 0.244f, 0.251f}, basinStone);
        addBox({0.f, 0.359f, 1.812f}, {9.807f, 0.149f, 0.286f}, pale);
        addBox({0.f, 0.489f, 1.574f}, {9.608f, 0.137f, 0.239f}, basinStone);

        for (auto side: {-1.f, 1.f})
        {
            addBox({side * 4.873f, 0.447f, -0.167f},
                   {0.212f, 0.354f, 4.11f},
                   basinStone);
            addBox({side * 4.878f, 0.612f, -0.169f}, {0.227f, 0.061f, 4.173f}, pale);
            addBox({side * 4.603f, 0.814f, -1.882f},
                   {0.713f, 0.921f, 0.534f},
                   basinStone);
        }
    }

    void addEvergreens(float side)
    {
        constexpr auto numShrubs = 4;

        addBox({side * 6.89f, 0.939f, -2.302f}, {2.878f, 1.822f, 0.172f}, granite);
        addBox({side * 6.89f, 1.96f, -2.304f}, {2.878f, 0.361f, 0.264f}, brass);
        addBox({side * 6.89f, 2.131f, -2.307f}, {2.916f, 0.059f, 0.279f}, brass);
        addBox({side * 6.89f, 1.791f, -2.293f}, {2.903f, 0.054f, 0.251f}, bronze);

        for (auto index = 0; index < numShrubs; ++index)
        {
            auto shrub = (float) index;
            auto x = side * (5.806f + shrub * 0.716f);
            auto height = 1.794f + 0.357f * std::sin(shrub * 1.746f + side * 0.52f);

            auto at = [&](float share, float shift = 0.f)
            { return Vec3 {x + shift, 2.113f + share * height, -2.292f}; };

            solids.add(
                {.shape = GoldCasting::limb({{at(0.f), 0.337f, 0.106f},
                                             {at(0.46f), 0.379f, 0.11f},
                                             {at(0.78f), 0.216f, 0.086f},
                                             {at(0.977f, 0.012f), 0.041f, 0.032f}},
                                            8),
                 .colour = evergreen});
        }
    }

    void addMountain()
    {
        GoldCasting::addGold(
            solids,
            GoldCasting::limb({{{-0.056f, 0.516f, -0.148f}, 1.684f, 0.94f},
                               {{-0.035f, 0.696f, -0.132f}, 1.69f, 0.932f},
                               {{-0.071f, 1.119f, -0.175f}, 1.516f, 0.822f},
                               {{-0.169f, 1.718f, -0.187f}, 1.137f, 0.676f},
                               {{-0.107f, 2.411f, -0.179f}, 0.591f, 0.448f},
                               {{0.06f, 2.83f, -0.121f}, 0.292f, 0.17f}},
                              16));
        GoldCasting::addGold(
            solids,
            GoldCasting::limb({{{0.998f, 0.539f, -0.183f}, 0.784f, 0.772f},
                               {{0.949f, 0.671f, -0.169f}, 0.749f, 0.735f},
                               {{1.064f, 1.992f, -0.245f}, 0.248f, 0.348f},
                               {{1.019f, 2.279f, -0.261f}, 0.113f, 0.193f},
                               {{0.982f, 2.337f, -0.243f}, 0.031f, 0.049f}},
                              11));
    }

    void addZodiac()
    {
        constexpr auto strokeAcross = 0.034f;
        constexpr auto strokeUp = 0.043f;
        constexpr auto strokeWidth = 0.05f;
        constexpr auto outside = 2.022f;

        GoldCasting::addGold(solids, zodiacRing());

        auto& signs = zodiacSigns();

        for (auto index = std::size_t {}; index < signs.size(); ++index)
        {
            auto turn = eacp::Maths::radians(30.f) * (float) index;
            auto& strokes = signs[index];

            auto at = [&](const Stroke& stroke)
            {
                return onRing(turn + stroke.across * strokeAcross,
                              stroke.up * strokeUp,
                              outside);
            };

            for (auto end = 1; end < strokes.size(); ++end)
                addGoldBar(at(strokes[end - 1]), at(strokes[end]), strokeWidth);
        }
    }

    eacp::Vector<Solid> solids {};
};
} // namespace

eacp::Vector<Solid> prometheus()
{
    auto sculptor = GardenSculptor {};
    sculptor.addWall();
    sculptor.addBasin();
    sculptor.addEvergreens(-1.f);
    sculptor.addEvergreens(1.f);
    sculptor.addMountain();
    sculptor.addZodiac();
    addPrometheusFigure(sculptor.solids);
    return std::move(sculptor.solids);
}
} // namespace blendiny::Landmarks::RockefellerGardens
