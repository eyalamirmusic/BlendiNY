#pragma once

#include "Landmark.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>

// The statue is worked out from formulas in metres above its own feet. x is to the
// right of someone who looks at its face, and z towards them. From
// districts/liberty.js in Blendi's Manhattan, MIT License, Copyright (c) 2026
// Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::LibertySculpt
{
using eacp::Maths::Vec3;

constexpr auto fullTurn = eacp::Maths::radians(360.f);
constexpr auto copper = Shapes::SrgbColour {0x76, 0xb0, 0x9a};

float square(float value);

// 1 at 0, and falls to nothing on both sides.
float bump(float value);

// A colour in more or less light, from hollows to ridges: 1 is the colour itself.
Shapes::SrgbColour inLight(Shapes::SrgbColour colour, float light);

struct SkinPoint
{
    Vec3 at {};
    float light = 1.f;
};

// Its middle, its half width and its half depth.
using PathPoint = std::array<float, 5>;

constexpr PathPoint roundAt(float x, float y, float z, float radius)
{
    return {x, y, z, radius, radius};
}

template <std::size_t size>
using Table = eacp::Vector<std::array<float, size>>;

// A smooth curve through evenly spread rows, from 0 at the first to 1 at the last.
template <std::size_t size>
std::array<float, size> alongTable(const Table<size>& rows, float share)
{
    auto last = rows.size() - 1;
    auto place = std::clamp(share, 0.f, 1.f) * (float) last;
    auto row = std::min(last - 1, (int) place);
    auto t = place - (float) row;

    auto& before = rows[std::max(0, row - 1)];
    auto& from = rows[row];
    auto& to = rows[row + 1];
    auto& after = rows[std::min(last, row + 2)];
    auto result = std::array<float, size> {};

    for (auto i = std::size_t {}; i < size; ++i)
    {
        auto slope = to[i] - before[i];
        auto bend = 2.f * before[i] - 5.f * from[i] + 4.f * to[i] - after[i];
        auto twist = 3.f * (from[i] - to[i]) + after[i] - before[i];
        result[i] = from[i] + 0.5f * t * (slope + t * (bend + t * twist));
    }

    return result;
}

// A limb, a fold or a lock of hair, closed at both ends.
struct Tube
{
    Table<5> path {};
    int sides = 5;
    int rows = 1;
    float light = 1.f;

    // The tube's depth is measured towards here. Never along the path.
    Vec3 guide {0.f, 0.f, 1.f};

    // Ridges along the tube.
    int grooves = 0;
};

// Adds closed parts of one colour to a landmark, about its solids' axis.
struct Sculptor
{
    // Turned about its own origin, by radians from its front to its right.
    struct Place
    {
        Vec3 origin {};
        float turn = 0.f;
    };

    // The samples are of a row's height and of the way around it, both from 0 to 1.
    // Seen from outside, a row runs to the right.
    template <typename Sample>
    void addSkin(int sides, int rows, const Sample& sample)
    {
        auto loft =
            Loft {.pointsPerRow = sides, .rowsAreRings = true, .hasCaps = true};

        for (auto row = 0; row <= rows; ++row)
            addRow(loft,
                   [&](float around)
                   { return sample((float) row / (float) rows, around); });

        add(std::move(loft));
    }

    template <typename Sample>
    void addRow(Loft& loft, const Sample& sample) const
    {
        for (auto side = 0; side < loft.pointsPerRow; ++side)
        {
            auto [at, light] = sample((float) side / (float) loft.pointsPerRow);
            loft.points.add({placed(at), inLight(colour, light)});
        }
    }

    void addTube(const Tube& tube);
    void addBall(const Vec3& middle, const Vec3& radii);

    // A level ring around the place's own axis.
    void addHoop(float height, float radius, float thickness, int sides);

    void add(Loft loft);

    Vec3 placed(const Vec3& point) const;

    eacp::Vector<Solid>& solids;
    Place place {};
    Shapes::SrgbColour colour = copper;
};
} // namespace blendiny::Landmarks::LibertySculpt
