#include "LibertySculpt.h"

#include <algorithm>
#include <utility>

// From districts/liberty.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LibertySculpt
{
namespace
{
// Of a colour's channel, both from 0 to 1.
float lightOfChannel(std::uint8_t channel)
{
    return std::pow(((float) channel / 255.f + 0.055f) / 1.055f, 2.4f);
}

std::uint8_t channelOfLight(float light)
{
    auto value = 1.055f * std::pow(std::clamp(light, 0.f, 1.f), 1.f / 2.4f) - 0.055f;
    return (std::uint8_t) std::lround(std::max(value, 0.f) * 255.f);
}
} // namespace

float square(float value)
{
    return value * value;
}

float bump(float value)
{
    return std::exp(-value * value);
}

Shapes::SrgbColour inLight(Shapes::SrgbColour colour, float light)
{
    auto [red, green, blue] = colour;

    return {channelOfLight(lightOfChannel(red) * light * 0.98f),
            channelOfLight(lightOfChannel(green) * light),
            channelOfLight(lightOfChannel(blue) * light * (0.97f + 0.04f * light))};
}

void Sculptor::addTube(const Tube& tube)
{
    addSkin(tube.sides,
            tube.rows,
            [&](float share, float around)
            {
                constexpr auto nearby = 0.001f;

                auto middleAt = [&](float place)
                {
                    auto point = alongTable(tube.path, place);
                    return Vec3 {point[0], point[1], point[2]};
                };

                auto along = eacp::Maths::normalize(middleAt(share + nearby)
                                                    - middleAt(share - nearby));
                auto right = eacp::Maths::normalize(cross(along, tube.guide));
                auto front = cross(right, along);

                auto turn = fullTurn * around;
                auto [x, y, z, width, depth] = alongTable(tube.path, share);
                auto ridge = tube.grooves == 0
                                 ? 1.f
                                 : 1.f
                                       + 0.058f
                                             * std::sin((float) tube.grooves * turn
                                                        - 1.6f * share);

                return SkinPoint {Vec3 {x, y, z}
                                      + right * (std::sin(turn) * width * ridge)
                                      + front * (std::cos(turn) * depth * ridge),
                                  tube.light * ridge * ridge};
            });
}

void Sculptor::addBall(const Vec3& middle, const Vec3& radii)
{
    constexpr auto sides = 14;
    constexpr auto rows = 8;

    addSkin(sides,
            rows,
            [&](float share, float around)
            {
                auto climb = fullTurn * 0.5f * share;
                auto turn = fullTurn * around;
                auto reach = share > 0.f && share < 1.f ? std::sin(climb) : 0.f;

                return SkinPoint {middle
                                  + Vec3 {radii.x * reach * std::sin(turn),
                                          -radii.y * std::cos(climb),
                                          radii.z * reach * std::cos(turn)}};
            });
}

void Sculptor::addHoop(float height, float radius, float thickness, int sides)
{
    constexpr auto rows = 5;

    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true};

    for (auto row = 0; row <= rows; ++row)
    {
        auto climb = fullTurn * (float) (row % rows) / (float) rows;
        auto reach = radius + thickness * std::sin(climb);
        auto y = height - thickness * std::cos(climb);

        addRow(loft,
               [&](float around)
               {
                   auto turn = fullTurn * around;
                   return SkinPoint {
                       {reach * std::sin(turn), y, reach * std::cos(turn)}};
               });
    }

    add(std::move(loft));
}

void Sculptor::add(Loft loft)
{
    solids.add({.shape = std::move(loft), .colour = colour});
}

Vec3 Sculptor::placed(const Vec3& point) const
{
    auto [x, z] = Frame {{place.origin.x, place.origin.z}, place.turn}.toWorld(
        {point.x, point.z});
    return {x, place.origin.y + point.y, z};
}
} // namespace blendiny::Landmarks::LibertySculpt
