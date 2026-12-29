#pragma once

#include <eacp/Core/Maths/Vec.h>
#include <eacp/Core/Utils/Containers.h>

#include <cstdint>
#include <optional>

namespace blendiny::Render
{
using eacp::Maths::Vec2;

// Metres along the street grid's x and y. Each such cell of a road has room for one
// RoadCut and one iron cover, in the same place.
constexpr auto cutCellWidth = 8.56f;
constexpr auto cutCellLength = 12.82f;

// Counted from the world's origin.
struct CutCell
{
    bool operator==(const CutCell&) const = default;

    int column = 0;
    int row = 0;
};

// Along world x and z.
Vec2 middleOf(CutCell cell);

struct CellCover
{
    CutCell cell;

    // Along world x and z, in metres.
    Vec2 middle;
    float radius = 0.f;
};

// Which cells the ground's noise gives an iron cover, wherever there is a road. The
// const members are safe to call from several threads at once.
class CellCovers
{
public:
    CellCovers();

    std::optional<CellCover> coverIn(CutCell cell) const;

    // Those with their middle in a rectangle along world x and z.
    eacp::Vector<CellCover> coversBetween(const Vec2& lowest,
                                          const Vec2& highest) const;

private:
    eacp::Vector<std::uint8_t> noise;
};
} // namespace blendiny::Render
