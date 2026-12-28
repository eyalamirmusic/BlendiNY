#include "WaterTanks.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Shapes
{
namespace
{
// The sizes, colours and limits are from city/roofs.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto drumHeightPerDiameter = 1.08f;
constexpr auto coneHeightPerDiameter = 0.2675f;
constexpr auto coneOverhang = 0.123f;
constexpr auto numDrumSides = 16;

constexpr auto drumTones = std::array {SrgbColour {0xce, 0xbc, 0xa5},
                                       SrgbColour {0xff, 0xee, 0xca},
                                       SrgbColour {0xe5, 0xe2, 0xd9},
                                       SrgbColour {0xdd, 0xd6, 0xc8},
                                       SrgbColour {0x93, 0x8d, 0x83}};

constexpr auto coneTones = std::array {SrgbColour {0x98, 0x93, 0x8f},
                                       SrgbColour {0xd4, 0xd3, 0xce},
                                       SrgbColour {0x89, 0x85, 0x82},
                                       SrgbColour {0xca, 0xc2, 0xb1},
                                       SrgbColour {0x7d, 0x7d, 0x7c},
                                       SrgbColour {0xe1, 0xe2, 0xe1}};

constexpr auto averageStave = SrgbColour {0x8a, 0x7a, 0x66};
constexpr auto steelTone = SrgbColour {0x96, 0x95, 0x90};
constexpr auto platformTone = SrgbColour {0x48, 0x47, 0x43};

SrgbColour multiplied(SrgbColour a, SrgbColour b)
{
    auto multiply = [](std::uint8_t x, std::uint8_t y)
    { return (std::uint8_t) (x * y / 255); };

    return {multiply(a.red, b.red),
            multiply(a.green, b.green),
            multiply(a.blue, b.blue)};
}

struct TankMesher
{
    // The legs' square is the tank's own frame.
    TankMesher(RoofDetailMesh& meshToUse, const WaterTank& tankToUse)
        : mesh(meshToUse)
        , tank(tankToUse)
        , radius(tank.size.diameter * 0.5f)
    {
        auto x = tank.legs[1].x - tank.legs[0].x;
        auto z = tank.legs[1].z - tank.legs[0].z;
        auto length = std::hypot(x, z);
        axis = {x / length, z / length};
    }

    Vec3 at(float x, float height, float z) const
    {
        return {tank.centre.x + x * axis.x - z * axis.z,
                tank.roofHeight + height,
                tank.centre.z + x * axis.z + z * axis.x};
    }

    void addBox(World::PointXZ centre,
                float halfWidth,
                float bottom,
                float top,
                SrgbColour colour)
    {
        auto west = centre.x - halfWidth;
        auto east = centre.x + halfWidth;
        auto north = centre.z - halfWidth;
        auto south = centre.z + halfWidth;

        auto corners = std::array {World::PointXZ {west, south},
                                   World::PointXZ {east, south},
                                   World::PointXZ {east, north},
                                   World::PointXZ {west, north}};

        for (auto side = 0; side < 4; ++side)
        {
            auto [x1, z1] = corners[side];
            auto [x2, z2] = corners[(side + 1) % 4];
            mesh.addFace({at(x1, bottom, z1),
                          at(x2, bottom, z2),
                          at(x2, top, z2),
                          at(x1, top, z1)},
                         colour);
        }
    }

    void addSquare(float halfWidth, float height, bool facesUp, SrgbColour colour)
    {
        auto firstZ = facesUp ? halfWidth : -halfWidth;

        mesh.addFace({at(-halfWidth, height, firstZ),
                      at(halfWidth, height, firstZ),
                      at(halfWidth, height, -firstZ),
                      at(-halfWidth, height, -firstZ)},
                     colour);
    }

    void addStand()
    {
        constexpr auto halfPost = 0.07f;
        constexpr auto halfRiser = 0.087f;

        auto height = tank.size.legHeight;
        auto platformBottom = height - 0.206f;
        auto toLeg = radius * legCircle * std::sqrt(0.5f);

        for (auto x: {-toLeg, toLeg})
            for (auto z: {-toLeg, toLeg})
                addBox({x, z}, halfPost, 0.f, platformBottom, steelTone);

        addBox({}, halfRiser, 0.f, platformBottom, steelTone);

        auto halfPlatform = tank.size.diameter * 0.421f;
        addBox({}, halfPlatform, platformBottom, height + 0.02f, platformTone);
        addSquare(halfPlatform, platformBottom, false, platformTone);
        addSquare(halfPlatform, height + 0.02f, true, platformTone);
    }

    // Smooth around the tank. `rise` is how far the normal points up.
    RoofDetailVertex around(float side,
                            float distance,
                            float height,
                            float rise,
                            SrgbColour colour) const
    {
        auto angle = eacp::Maths::radians(side * 360.f / numDrumSides);
        auto x = std::cos(angle);
        auto z = -std::sin(angle);
        auto outwards =
            Vec3 {x * axis.x - z * axis.z, rise, x * axis.z + z * axis.x};

        return {at(x * distance, height, z * distance),
                eacp::Maths::normalize(outwards),
                colour};
    }

    void addDrum(SrgbColour drumColour, SrgbColour coneColour)
    {
        auto bottom = tank.size.legHeight;
        auto top = tank.size.drumTop();
        auto rim = radius + coneOverhang;
        auto coneSlope = rim / (tank.size.coneTop() - top);

        for (auto side = 0; side < numDrumSides; ++side)
        {
            auto left = (float) side;
            auto right = left + 1.f;

            auto a = around(left, radius, bottom, 0.f, drumColour);
            auto b = around(right, radius, bottom, 0.f, drumColour);
            auto c = around(right, radius, top, 0.f, drumColour);
            auto d = around(left, radius, top, 0.f, drumColour);

            mesh.addTriangle(a, b, c);
            mesh.addTriangle(a, c, d);

            auto rimLeft = around(left, rim, top, coneSlope, coneColour);
            auto rimRight = around(right, rim, top, coneSlope, coneColour);
            auto apex =
                around(left + 0.5f, 0.f, tank.size.coneTop(), coneSlope, coneColour);

            mesh.addTriangle(rimLeft, rimRight, apex);
            mesh.addFace(
                {c.position, rimRight.position, rimLeft.position, d.position},
                platformTone);
            mesh.addFace({at(0.f, bottom, 0.f), b.position, a.position},
                         platformTone);
        }
    }

    // Of the circle through the legs, next to the drum's.
    static constexpr auto legCircle = 1.025f;

    RoofDetailMesh& mesh;
    const WaterTank& tank;
    World::PointXZ axis;
    float radius = 0.f;
};
} // namespace

WaterTankSize WaterTankSize::of(std::uint32_t roofSeed)
{
    return {.diameter = 3.04f + 0.072f * (float) (roofSeed % 11),
            .legHeight = 1.69f + 0.235f * (float) (roofSeed % 8)};
}

float WaterTankSize::drumTop() const
{
    return legHeight + diameter * drumHeightPerDiameter;
}

float WaterTankSize::coneTop() const
{
    return drumTop() + diameter * coneHeightPerDiameter;
}

eacp::Vector<WaterTank>
    placeWaterTanks(RoofFrame& roof, float roofHeight, int bin, int numTanks)
{
    constexpr auto roomAround = 0.52;
    constexpr auto largestRoofForOne = 395.0;

    auto size = WaterTankSize::of(roofSeedOf(bin));
    auto side = size.diameter + roomAround;
    auto tanks = eacp::Vector<WaterTank> {};

    auto place = [&](RoofItem item)
    {
        auto spot = roof.place(item, side, side);

        if (!spot)
            return;

        auto toLeg = size.diameter * 0.5 * TankMesher::legCircle * std::sqrt(0.5);
        auto [x, z] = spot->centre;

        tanks.add({.size = size,
                   .roofHeight = roofHeight,
                   .centre = roof.toWorld(spot->centre),
                   .legs = {roof.toWorld({x - toLeg, z + toLeg}),
                            roof.toWorld({x + toLeg, z + toLeg}),
                            roof.toWorld({x + toLeg, z - toLeg}),
                            roof.toWorld({x - toLeg, z - toLeg})}});
    };

    if (numTanks > 0)
        place(RoofItem::firstTank);

    if (numTanks > 1 && !tanks.empty() && roof.area() > largestRoofForOne)
        place(RoofItem::secondTank);

    return tanks;
}

void addWaterTank(RoofDetailMesh& mesh, const WaterTank& tank, int bin)
{
    auto seed = roofSeedOf(bin);
    auto drumTone = drumTones[seed % drumTones.size()];
    auto coneTone = coneTones[((seed >> 7) & 31u) % coneTones.size()];

    auto mesher = TankMesher {mesh, tank};
    mesher.addStand();
    mesher.addDrum(multiplied(drumTone, averageStave), coneTone);
}
} // namespace blendiny::Shapes
