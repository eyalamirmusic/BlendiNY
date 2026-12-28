#include "GoldCasting.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>
#include <utility>

// From districts/rockefeller.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::GoldCasting
{
namespace
{
constexpr auto wholeRound = eacp::Maths::radians(360.f);

struct Directions
{
    Vec3 right {};
    Vec3 front {};
};

void addRing(Loft& loft,
             const Vec3& middle,
             const Vec3& towardsRight,
             const Vec3& towardsFront)
{
    for (auto side = 0; side < loft.pointsPerRow; ++side)
    {
        auto turn = wholeRound * (float) side / (float) loft.pointsPerRow;
        loft.points.add({.at = middle + towardsRight * std::sin(turn)
                               + towardsFront * std::cos(turn)});
    }
}

// Those of x and z, after the shortest turn that takes y to `along`.
Directions acrossFrom(const Vec3& along)
{
    auto half = along + Vec3 {0.f, 1.f, 0.f};
    auto share = 1.f + along.y;

    return {Vec3 {1.f, 0.f, 0.f} - half * (along.x / share),
            Vec3 {0.f, 0.f, 1.f} - half * (along.z / share)};
}
} // namespace

Loft limb(const eacp::Vector<Section>& sections, int sides)
{
    using eacp::Maths::normalize;

    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true, .hasCaps = true};
    auto last = sections.size() - 1;

    for (auto index = 0; index <= last; ++index)
    {
        auto& [middle, width, depth] = sections[index];
        auto along = normalize(sections[std::min(index + 1, last)].middle
                               - sections[std::max(index - 1, 0)].middle);
        auto right = normalize(cross(along, Vec3 {0.f, 0.f, 1.f}));
        auto front = cross(right, along);

        addRing(loft, middle, right * width, front * (depth > 0.f ? depth : width));
    }

    return loft;
}

Loft lump(const Lump& shape)
{
    constexpr auto rows = 6;
    constexpr auto sides = 10;
    constexpr auto reachOfLength = 0.612f;

    auto& [from, to, width, depth] = shape;
    auto length = eacp::Maths::length(to - from);
    auto along = (to - from) / length;
    auto [right, front] = acrossFrom(along);
    auto middle = (from + to) * 0.5f;
    auto loft = Loft {.pointsPerRow = sides, .rowsAreRings = true, .hasCaps = true};

    for (auto row = 0; row <= rows; ++row)
    {
        auto climb = wholeRound * 0.5f * (float) row / (float) rows;
        auto reach = row > 0 && row < rows ? std::sin(climb) : 0.f;

        addRing(loft,
                middle - along * (std::cos(climb) * length * reachOfLength),
                right * (width * reach),
                front * (depth * reach));
    }

    return loft;
}

void addGold(eacp::Vector<Solid>& solids, Loft loft)
{
    solids.add({.shape = std::move(loft), .colour = gold, .isMetal = true});
}
} // namespace blendiny::Landmarks::GoldCasting
