#include "LibertyFigure.h"

#include <eacp/Core/Maths/Quat.h>

#include <algorithm>

// The formulas and the sizes are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks
{
namespace LibertyTablet
{
using namespace LibertySculpt;
using eacp::Maths::Quat;

constexpr auto shade = Shapes::SrgbColour {0x41, 0x7a, 0x6a};

// The tablet's own space has x across it, y up it and z out of its written side.
struct Pose
{
    Vec3 placed(const Vec3& point) const { return rotation * point + middle; }

    Table<5> placed(Table<5> path) const
    {
        for (auto& point: path)
        {
            auto [x, y, z] = placed(Vec3 {point[0], point[1], point[2]});
            point = {x, y, z, point[3], point[4]};
        }

        return path;
    }

    Vec3 middle {5.05f, 21.29f, 2.87f};
    Quat rotation = Quat::fromAxisAngle({0.f, 1.f, 0.f}, 1.09f)
                    * Quat::fromAxisAngle({1.f, 0.f, 0.f}, -0.151f)
                    * Quat::fromAxisAngle({0.f, 0.f, 1.f}, -0.345f);
};

struct Plate
{
    float width = 0.f;
    float height = 0.f;
    float back = 0.f;
    float front = 0.f;
    Shapes::SrgbColour colour = copper;
};

void addPlate(Sculptor& statue, const Pose& pose, const Plate& plate)
{
    auto up = pose.rotation * Vec3 {0.f, 1.f, 0.f};
    auto outwards = pose.rotation * Vec3 {0.f, 0.f, 1.f};
    auto top = plate.height * 0.5f;

    auto stationAt = [&](float across)
    {
        return Sweep::Station {
            statue.placed(pose.placed(Vec3 {across, 0.f, 0.f})), up, outwards};
    };

    statue.solids.add({Sweep {.section = {{-top, plate.back},
                                          {-top, plate.front},
                                          {top, plate.front},
                                          {top, plate.back}},
                              .path = {stationAt(plate.width * -0.5f),
                                       stationAt(plate.width * 0.5f)}},
                       plate.colour});
}

void addTabletSleeve(Sculptor& statue)
{
    constexpr auto numHangingFolds = 5;
    constexpr auto numShoulderFolds = 4;

    statue.addTube({.path = {LibertyFigure::tabletShoulder,
                             roundAt(3.38f, 24.92f, -0.67f, 2.12f),
                             roundAt(4.96f, 22.54f, -1.47f, 2.06f),
                             roundAt(6.03f, 20.17f, -1.79f, 1.87f),
                             roundAt(6.44f, 18.2f, -1.23f, 1.72f),
                             roundAt(6.01f, 16.72f, 0.52f, 1.21f),
                             roundAt(5.27f, 15.98f, 0.79f, 0.16f)},
                    .sides = 32,
                    .rows = 16,
                    .light = 0.9f,
                    .grooves = 8});

    for (auto index = 0; index < numHangingFolds; ++index)
    {
        auto f = (float) index * 0.36f;

        statue.addTube(
            {.path =
                 {roundAt(3.67f + f * 0.67f, 20.44f, 0.34f, 0.19f),
                  roundAt(4.33f + f * 0.93f, 18.86f, 1.06f, 0.27f),
                  roundAt(4.89f + f, 16.7f + f * 0.22f, 1.21f - f * 0.31f, 0.32f),
                  roundAt(5.66f + f, 16.33f + 0.61f * f, 0.89f - f * 0.3f, 0.203f),
                  roundAt(6.01f + f, 17.78f + 0.48f * f, -0.34f - f * 0.37f, 0.211f),
                  roundAt(6.41f + 0.7f * f, 19.42f + 0.67f * f, -1.43f, 0.196f)},
             .sides = 6,
             .rows = 10,
             .light = 1.03f,
             .guide = {1.f, 0.f, 0.16f}});
    }

    for (auto index = 0; index < numShoulderFolds; ++index)
    {
        auto step = (float) index;
        auto z = -0.93f + step * 0.59f;
        auto endInsideTheSleeve = std::min(z - 0.54f, -0.6f);

        statue.addTube({.path = {roundAt(1.01f, 27.17f, 0.12f, 0.096f),
                                 roundAt(2.57f, 26.53f, z + 0.4f, 0.2f),
                                 roundAt(3.68f, 25.25f, z, 0.24f),
                                 roundAt(4.74f, 22.3f, z - 0.29f, 0.26f),
                                 roundAt(5.83f, 20.61f, endInsideTheSleeve, 0.15f)},
                        .sides = 6,
                        .rows = 10,
                        .light = 0.95f + step * 0.057f});
    }
}

// Hangs over the forearm, behind and below the tablet's near edge.
void addClothOverForearm(Sculptor& statue, const Pose& pose)
{
    constexpr auto numFolds = 4;

    for (auto index = 0; index < numFolds; ++index)
    {
        auto step = (float) index;
        auto x = 3.8f - 0.38f * step;

        statue.addTube(
            {.path = pose.placed({roundAt(x + 0.53f, 1.53f, -0.56f, 0.128f),
                                  roundAt(x, 0.5f, 0.08f, 0.39f),
                                  roundAt(x, 0.01f, 0.83f, 0.4f),
                                  roundAt(x, -1.43f, 1.65f, 0.35f),
                                  roundAt(x, -2.66f, 1.13f, 0.29f),
                                  roundAt(x, -4.03f, 0.48f, 0.22f),
                                  roundAt(x - 0.49f, -4.83f, -0.76f, 0.36f),
                                  roundAt(x - 1.42f, -4.34f, -1.19f, 0.15f)}),
             .sides = 7,
             .rows = 14,
             .light = 0.98f - 0.05f * step,
             .guide = {1.f, 0.f, 0.f}});
    }
}

void addForearmAndHand(Sculptor& statue, const Pose& pose)
{
    constexpr auto numFingers = 4;

    statue.addTube({.path = pose.placed({{4.54f, -0.75f, -2.12f, 1.22f, 1.22f},
                                         {3.47f, -0.97f, -0.7f, 1.15f, 1.15f},
                                         {2.99f, -1.17f, 0.97f, 1.02f, 1.02f},
                                         {1.62f, -1.29f, 1.46f, 0.92f, 0.92f},
                                         {0.23f, -1.09f, 1.27f, 0.76f, 0.76f},
                                         {-0.76f, -1.01f, 1.08f, 0.82f, 0.62f},
                                         {-1.53f, -0.97f, 0.99f, 0.92f, 0.55f}}),
                    .sides = 14,
                    .rows = 12,
                    .light = 0.92f,
                    .guide = {0.f, 1.f, 0.f}});

    for (auto index = 0; index < numFingers; ++index)
    {
        auto y = -1.52f + (float) index * 0.37f;

        statue.addTube(
            {.path = pose.placed({roundAt(-0.54f, y - 0.26f, 1.36f, 0.186f),
                                  roundAt(-1.37f, y, 1.38f, 0.225f),
                                  roundAt(-2.09f, y + 0.13f, 1.13f, 0.214f),
                                  roundAt(-2.29f, y + 0.24f, 0.64f, 0.189f),
                                  roundAt(-2.28f, y + 0.29f, 0.02f, 0.177f),
                                  roundAt(-2.13f, y + 0.33f, -0.31f, 0.115f)}),
             .sides = 7,
             .rows = 9,
             .guide = {0.f, 1.f, 0.f}});
    }

    statue.addTube({.path = pose.placed({roundAt(-0.56f, -0.82f, 1.04f, 0.36f),
                                         roundAt(-0.98f, -0.32f, 0.93f, 0.29f),
                                         roundAt(-1.07f, 0.27f, 0.64f, 0.23f),
                                         roundAt(-1.19f, 0.55f, 0.5f, 0.13f)}),
                    .sides = 7,
                    .rows = 6});
}
} // namespace LibertyTablet

void addLibertyTablet(Landmark& landmark)
{
    using LibertyTablet::addPlate;

    auto statue = LibertySculpt::Sculptor {landmark.solids, LibertyFigure::body};
    auto pose = LibertyTablet::Pose {};

    LibertyTablet::addTabletSleeve(statue);
    LibertyTablet::addForearmAndHand(statue, pose);
    LibertyTablet::addClothOverForearm(statue, pose);
    addPlate(statue, pose, {4.14f, 7.19f, -0.305f, 0.305f});
    addPlate(statue, pose, {3.96f, 6.98f, 0.273f, 0.351f, LibertyTablet::shade});
    addPlate(statue, pose, {3.81f, 6.83f, 0.331f, 0.389f});
}
} // namespace blendiny::Landmarks
