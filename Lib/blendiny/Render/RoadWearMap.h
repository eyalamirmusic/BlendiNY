#pragma once

#include "CutCells.h"
#include "Mesh.h"

#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
using eacp::Maths::Vec2;

// Square cells that know the lane they lie in. Blocks of them are kept only where
// there are lanes.
constexpr auto laneCellSize = 2.5f;
constexpr auto laneCellsPerBlock = 4;
constexpr auto roadWearSpacing = laneCellSize * laneCellsPerBlock;

// Blocks lie side by side in rows of this many.
constexpr auto laneBlocksPerRow = 512;

// In the third byte of a point, from here on: one bit for each CutCell that can have
// its middle beside the point, by whether its column and its row are odd.
constexpr auto firstCoverBit = 16;

// Which way traffic drives past the middle of a cell, and where.
struct LaneCell
{
    static constexpr auto mostUse = 7;

    // `use` counts from 0 for a road without a lane. The direction has length 1,
    // along world x and z. The middle lies less than 4 m from the lane's centre, and
    // the distance is positive on the driver's right.
    static LaneCell
        passing(float directionX, float directionZ, float metresFromCentre, int use);

    std::array<std::uint8_t, 4> texel {};
};

// What the whole city's asphalt has been through, for a RoadWear.
struct RoadWearMap
{
    RoadWearMap(int numColumns, int numRows, const Vec2& originToUse);

    // Row by row and roadWearSpacing apart: see World::PavementSurvey. Counted from
    // the origin, the lowest x and z.
    void setAgeAndWear(int column, int row, std::uint8_t ageAndWear);

    // Counted in cells from the origin. Outside the map they are ignored.
    void setLane(int cellX, int cellZ, const LaneCell& lane);

    // Shows the iron cover that CellCovers has there. Ignored outside the map.
    void addCover(CutCell cell);

    int gpuBytes() const;

    int columns = 0;
    int rows = 0;
    Vec2 origin;

    // One texel per point: 20 bits for the number of its block, the lowest first, four
    // for covers, then its age and wear. Block 0 has no lanes.
    eacp::Vector<std::uint8_t> points;

    // Whole blocks, one after the other.
    eacp::Vector<LaneCell> cells;
};

// Main thread only.
struct RoadWearTextures
{
    explicit RoadWearTextures(const RoadWearMap& map);

    bool isValid() const { return points.isValid() && lanes.isValid(); }

    eacp::GPU::Texture points;
    eacp::GPU::Texture lanes;
    int columns = 0;
    int rows = 0;
    Vec2 origin;
};
} // namespace blendiny::Render
