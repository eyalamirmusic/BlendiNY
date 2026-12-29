// Ported from cpRestore() and cpHasLid() in city/pavement.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "CutCells.h"

#include "GroundNoise.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Render
{
namespace
{
constexpr auto cutGridCosine = 0.998027f;
constexpr auto cutGridSine = 0.062791f;

Vec2 ontoCutGrid(const Vec2& world)
{
    return {world.x * cutGridCosine - world.y * cutGridSine,
            world.x * cutGridSine + world.y * cutGridCosine};
}

Vec2 offCutGrid(const Vec2& grid)
{
    return {grid.x * cutGridCosine + grid.y * cutGridSine,
            grid.y * cutGridCosine - grid.x * cutGridSine};
}

// How far the cut's middle lies from the cell's, along one axis.
float shiftOf(float cellSize, float halfCut, float place, float side)
{
    constexpr auto edge = 1.124f;
    auto room = std::max(cellSize - halfCut * 2.f - edge, 0.f);
    auto turns = side * 19.f;
    auto sign = turns - std::floor(turns) >= 0.5f ? -1.f : 1.f;
    return sign * (place - 0.5f) * room;
}
} // namespace

Vec2 middleOf(CutCell cell)
{
    return offCutGrid({((float) cell.column + 0.5f) * cutCellWidth,
                       ((float) cell.row + 0.5f) * cutCellLength});
}

CellCovers::CellCovers()
    : noise(groundNoiseBytes())
{
}

std::optional<CellCover> CellCovers::coverIn(CutCell cell) const
{
    constexpr auto mask = groundNoiseSize - 1;
    auto* texel =
        &noise[((cell.row & mask) * groundNoiseSize + (cell.column & mask)) * 4];
    auto seed = [&](int channel) { return (float) texel[channel] / 255.f; };

    auto isWithoutCut = seed(0) < 0.533f;
    auto isInLargeCut = seed(0) < 0.662f && seed(3) > 0.44f;

    if (!isWithoutCut && !isInLargeCut)
        return {};

    auto halfWidth = 0.448f + 1.162f * seed(3);
    auto halfLength = 0.93f + 2.417f * seed(2);

    auto runsAlongX = seed(1) < 0.42f;

    if (runsAlongX)
        std::swap(halfWidth, halfLength);

    auto shift = offCutGrid({shiftOf(cutCellWidth, halfWidth, seed(0), seed(2)),
                             shiftOf(cutCellLength, halfLength, seed(1), seed(3))});
    auto middle = middleOf(cell);

    return CellCover {
        cell, {middle.x + shift.x, middle.y + shift.y}, 0.361f + 0.063f * seed(1)};
}

eacp::Vector<CellCover> CellCovers::coversBetween(const Vec2& lowest,
                                                  const Vec2& highest) const
{
    auto corners = {ontoCutGrid(lowest),
                    ontoCutGrid({highest.x, lowest.y}),
                    ontoCutGrid({lowest.x, highest.y}),
                    ontoCutGrid(highest)};
    auto [left, right] = std::ranges::minmax(corners, {}, &Vec2::x);
    auto [top, bottom] = std::ranges::minmax(corners, {}, &Vec2::y);

    auto cellAt = [](float metres, float size)
    { return (int) std::floor(metres / size); };

    auto covers = eacp::Vector<CellCover> {};

    for (auto row = cellAt(top.y, cutCellLength);
         row <= cellAt(bottom.y, cutCellLength);
         ++row)
        for (auto column = cellAt(left.x, cutCellWidth);
             column <= cellAt(right.x, cutCellWidth);
             ++column)
            if (auto cover = coverIn({column, row});
                cover && cover->middle.x >= lowest.x && cover->middle.x < highest.x
                && cover->middle.y >= lowest.y && cover->middle.y < highest.y)
                covers.add(*cover);

    return covers;
}
} // namespace blendiny::Render
