// Cells are packed as in city/pavement.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
#include "RoadWearMap.h"

#include <blendiny/World/PavementSurvey.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
using namespace eacp::GPU;

namespace
{
constexpr auto bytesPerRoadPoint = 4;
constexpr auto cellsInLaneBlock = laneCellsPerBlock * laneCellsPerBlock;

Texture bytesTexture(int width, int height, const void* bytes)
{
    return Device::shared().makeTexture({.width = width, .height = height}, bytes);
}

Texture laneTexture(const eacp::Vector<LaneCell>& cells)
{
    auto numBlocks = cells.size() / cellsInLaneBlock;
    auto width = laneBlocksPerRow * laneCellsPerBlock;
    auto height =
        (numBlocks + laneBlocksPerRow - 1) / laneBlocksPerRow * laneCellsPerBlock;
    auto texels = eacp::Vector<LaneCell>(width * height);

    for (auto index = 0; index < cells.size(); ++index)
    {
        auto block = index / cellsInLaneBlock;
        auto within = index % cellsInLaneBlock;
        auto x = block % laneBlocksPerRow * laneCellsPerBlock
                 + within % laneCellsPerBlock;
        auto y = block / laneBlocksPerRow * laneCellsPerBlock
                 + within / laneCellsPerBlock;

        texels[y * width + x] = cells[index];
    }

    return bytesTexture(width, height, texels.data());
}
} // namespace

LaneCell LaneCell::passing(float directionX,
                           float directionZ,
                           float metresFromCentre,
                           int use)
{
    auto packedDirection = [](float component)
    { return (std::uint8_t) (128 + std::lround(component * 127.f)); };

    auto distance = (int) std::lround(metresFromCentre * 1024.f) + 4096;

    return {{packedDirection(directionX),
             packedDirection(directionZ),
             (std::uint8_t) (distance >> 5),
             (std::uint8_t) ((distance & 31) * 8 + std::clamp(use, 0, mostUse))}};
}

RoadWearMap::RoadWearMap(int numColumns, int numRows, const Vec2& originToUse)
    : columns(numColumns)
    , rows(numRows)
    , origin(originToUse)
    , points(numColumns * numRows * bytesPerRoadPoint)
    , cells(cellsInLaneBlock)
{
    for (auto row = 0; row < rows; ++row)
        for (auto column = 0; column < columns; ++column)
            setAgeAndWear(column, row, World::PavementSurvey::unsurveyed);
}

void RoadWearMap::setAgeAndWear(int column, int row, std::uint8_t ageAndWear)
{
    points[(row * columns + column) * bytesPerRoadPoint + 3] = ageAndWear;
}

void RoadWearMap::setLane(int cellX, int cellZ, const LaneCell& lane)
{
    auto column = cellX / laneCellsPerBlock;
    auto row = cellZ / laneCellsPerBlock;

    if (cellX < 0 || cellZ < 0 || column >= columns || row >= rows)
        return;

    auto* point = &points[(row * columns + column) * bytesPerRoadPoint];
    auto block = point[0] | point[1] << 8 | point[2] % firstCoverBit << 16;

    if (block == 0)
    {
        block = cells.size() / cellsInLaneBlock;
        cells.resize(cells.size() + cellsInLaneBlock);
        point[0] = (std::uint8_t) block;
        point[1] = (std::uint8_t) (block >> 8);
        point[2] = (std::uint8_t) (point[2] | block >> 16);
    }

    cells[block * cellsInLaneBlock + cellZ % laneCellsPerBlock * laneCellsPerBlock
          + cellX % laneCellsPerBlock] = lane;
}

void RoadWearMap::addCover(CutCell cell)
{
    auto middle = middleOf(cell);
    auto column = (int) std::floor((middle.x - origin.x) / roadWearSpacing);
    auto row = (int) std::floor((middle.y - origin.y) / roadWearSpacing);

    if (column < 0 || row < 0 || column >= columns || row >= rows)
        return;

    auto bit = (cell.column & 1) + 2 * (cell.row & 1);
    auto& bits = points[(row * columns + column) * bytesPerRoadPoint + 2];
    bits = (std::uint8_t) (bits | firstCoverBit << bit);
}

int RoadWearMap::gpuBytes() const
{
    return points.size() + cells.size() * (int) sizeof(LaneCell);
}

RoadWearTextures::RoadWearTextures(const RoadWearMap& map)
    : points(bytesTexture(map.columns, map.rows, map.points.data()))
    , lanes(laneTexture(map.cells))
    , columns(map.columns)
    , rows(map.rows)
    , origin(map.origin)
{
}
} // namespace blendiny::Render
