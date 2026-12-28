#include "HuntPedestal.h"
#include "LandmarkEntries.h"
#include "LibertyFigure.h"
#include "TierStack.h"

#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
// The place, sizes and colours are from districts/liberty.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace FortWood
{
using HuntPedestal::capStone;
using HuntPedestal::granite;
using HuntPedestal::paleStone;
using HuntPedestal::stone;
using Shapes::SrgbColour;
using World::PointXZ;
using World::Ring;

constexpr auto roof = HuntPedestal::foot;
constexpr auto belowGround = 0.5f;

constexpr auto doorGreen = SrgbColour {0x3a, 0x4d, 0x4b};
constexpr auto darkGreen = SrgbColour {0x25, 0x2f, 0x30};
constexpr auto glass = SrgbColour {0x33, 0x44, 0x45};
constexpr auto gunRecess = SrgbColour {0x59, 0x4c, 0x3c};
constexpr auto gunOpening = SrgbColour {0x26, 0x28, 0x25};

// The edge from this corner to the next is the monument's entrance.
constexpr auto entranceCorner = 23;

constexpr auto gateway = -38.7f;
constexpr auto stairHead = -27.19f;
constexpr auto entranceMiddle = -0.143f;

const Ring& star()
{
    static const auto corners =
        Ring {{33.2f, -33.4f},  {33.f, -17.1f},   {44.9f, -11.8f}, {34.3f, -0.1f},
              {45.2f, 9.9f},    {46.f, 10.6f},    {33.1f, 17.8f},  {33.5f, 37.f},
              {17.6f, 34.2f},   {-0.2f, 51.6f},   {-18.6f, 32.9f}, {-33.7f, 36.f},
              {-34.4f, 35.5f},  {-34.2f, 16.1f},  {-47.4f, 10.f},  {-36.1f, -0.6f},
              {-47.f, -12.3f},  {-33.9f, -18.1f}, {-33.5f, -34.f}, {-17.1f, -33.8f},
              {-11.6f, -46.7f}, {-11.2f, -46.7f}, {-9.3f, -44.8f}, {-3.f, -38.6f},
              {2.7f, -38.8f},   {10.3f, -47.f},   {10.6f, -47.f},  {10.7f, -46.8f},
              {15.9f, -35.7f},  {16.9f, -33.6f}};

    return corners;
}

// Leaves the entrance's stairs open to the sky.
Ring starWithStairWell()
{
    auto ring = Ring {};

    for (auto corner = 0; corner < star().size(); ++corner)
    {
        ring.add(star()[corner]);

        if (corner == entranceCorner)
        {
            ring.add({star()[corner].x, stairHead});
            ring.add({star()[corner + 1].x, stairHead});
        }
    }

    return ring;
}

struct Side
{
    explicit Side(int index)
        : from(star()[index])
        , to(star()[(index + 1) % star().size()])
        , length(std::hypot(to.x - from.x, to.z - from.z))
    {
    }

    PointXZ outwards() const
    {
        return {(to.z - from.z) / length, (from.x - to.x) / length};
    }

    PointXZ at(float share) const
    {
        return {std::lerp(from.x, to.x, share), std::lerp(from.z, to.z, share)};
    }

    PointXZ from;
    PointXZ to;
    float length = 0.f;
};

// Where the lines at that distance outside both sides of a corner meet.
PointXZ mitre(int corner, float distance)
{
    auto before = Side {(corner + star().size() - 1) % star().size()}.outwards();
    auto after = Side {corner}.outwards();
    auto reach = distance / (1.f + before.x * after.x + before.z * after.z);
    auto [x, z] = star()[corner];

    return {x + (before.x + after.x) * reach, z + (before.z + after.z) * reach};
}

struct Coping
{
    float bottom = 0.f;
    float top = 0.f;
    float depth = 0.f;
    SrgbColour colour;
};

struct Builder
{
    void addBox(const eacp::Maths::Vec3& middle,
                const eacp::Maths::Vec3& size,
                SrgbColour colour)
    {
        solids.add({box(middle, size), colour});
    }

    void addCoping(const Coping& coping)
    {
        auto half = coping.depth * 0.5f;

        for (auto corner = 0; corner < star().size(); ++corner)
        {
            if (corner == entranceCorner)
                continue;

            auto next = (corner + 1) % star().size();
            auto plan = Towers::wound({mitre(corner, half),
                                       mitre(next, half),
                                       mitre(next, -half),
                                       mitre(corner, -half)});

            solids.add(
                {Frustum {coping.bottom, coping.top, plan, plan}, coping.colour});
        }
    }

    void addStairWell()
    {
        constexpr auto length = stairHead - gateway;
        constexpr auto middle = (stairHead + gateway) * 0.5f;
        constexpr auto firstFloor = 0.087f;
        constexpr auto wallHeight = roof + 0.03f + belowGround;

        for (auto& step:
             HuntPedestal::stepsOf({.start = {entranceMiddle, firstFloor, gateway},
                                    .uphill = {0.f, 0.f, 1.f},
                                    .length = length,
                                    .rise = roof - firstFloor,
                                    .width = 5.685f,
                                    .numSteps = 48,
                                    .depth = belowGround}))
            solids.add({step, paleStone});

        for (auto x: {-2.866f, 2.567f})
        {
            addBox({x, wallHeight * 0.5f - belowGround, middle},
                   {0.36f, wallHeight, length + 0.034f},
                   stone);
            addBox(
                {x, 8.949f, middle}, {0.428f, 0.963f, length + 0.124f}, paleStone);
            addBox({x, 9.466f, middle}, {0.571f, 0.151f, length + 0.301f}, capStone);
        }
    }

    void addGateway()
    {
        constexpr auto middle = -0.149f;
        constexpr auto numMullions = 7;

        addBox({middle, 8.024f, gateway - 0.255f}, {6.199f, 1.174f, 1.707f}, stone);
        addBox(
            {middle, 8.641f, gateway - 0.248f}, {6.457f, 0.243f, 2.007f}, capStone);
        addBox({middle, 5.856f, gateway + 0.449f}, {5.214f, 3.324f, 0.103f}, glass);
        addBox(
            {middle, 5.919f, gateway + 0.115f}, {5.157f, 0.297f, 0.367f}, doorGreen);
        addBox(
            {middle, 7.126f, gateway + 0.023f}, {5.204f, 0.626f, 0.554f}, doorGreen);
        addBox({middle, 3.977f, gateway + 0.074f}, {5.192f, 0.598f, 0.45f}, granite);

        for (auto index = 0; index < numMullions; ++index)
        {
            auto x = middle + 0.718f * (float) (index - numMullions / 2);
            addBox(
                {x, 5.825f, gateway + 0.175f}, {0.094f, 3.157f, 0.221f}, darkGreen);
        }

        for (auto x: {-2.836f, 2.537f})
            addBox({x, 3.7f, -38.837f}, {0.534f, 8.4f, 1.37f}, granite);

        for (auto x: {-1.914f, 1.616f})
            addBox(
                {x, 1.871f, gateway + 0.031f}, {1.284f, 3.654f, 0.177f}, darkGreen);
    }

    eacp::Vector<Solid> solids;
};

SolidGroup gunPorts()
{
    constexpr auto shortestSide = 7.f;
    constexpr auto fromTheMiddle = 0.29f;

    auto ports = SolidGroup {
        .solids = {{box({0.f, 1.01f, 0.054f}, {1.16f, 1.8f, 0.19f}), gunRecess},
                   {box({0.f, 1.3f, 0.168f}, {0.6f, 1.13f, 0.084f}), gunOpening},
                   {box({0.f, 1.91f, 0.19f}, {0.87f, 0.19f, 0.22f}), capStone}}};

    for (auto index = 0; index < star().size(); ++index)
    {
        auto side = Side {index};
        auto [x, z] = side.outwards();

        if (side.length > shortestSide)
            for (auto share: {0.5f - fromTheMiddle, 0.5f + fromTheMiddle})
                ports.places.add({side.at(share), std::atan2(x, z)});
    }

    return ports;
}
} // namespace FortWood

Landmark fortWood()
{
    auto fort = Towers::Stack {};
    auto& walls = fort.add(FortWood::starWithStairWell(), 0.f, FortWood::roof);
    Towers::makeBlank(walls, FortWood::granite);
    walls.roofColour = FortWood::paleStone;

    auto builder = FortWood::Builder {huntPedestal()};
    builder.addCoping({8.57f, 9.11f, 0.39f, FortWood::granite});
    builder.addCoping({9.085f, 9.215f, 0.53f, FortWood::capStone});
    builder.addStairWell();
    builder.addGateway();

    auto landmark = Landmark {.name = "Fort Wood",
                              .bins = {1000002},
                              .frame = {{-1080.0793f, 5090.883f}, 1.15183f},
                              .tiers = std::move(fort.tiers),
                              .solids = std::move(builder.solids),
                              .solidGroups = {FortWood::gunPorts()}};
    addLibertyFigure(landmark);
    return landmark;
}
} // namespace blendiny::Landmarks
