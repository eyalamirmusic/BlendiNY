#pragma once

#include "Points.h"

#include <blendiny/GameData/GameData.h>

#include <cstdint>

namespace blendiny::World
{
// The bare ground's height on a square grid.
class Terrain
{
public:
    // Throws std::runtime_error unless this is a whole relief.bin.
    explicit Terrain(GameData::Bytes relief);

    static Terrain embedded();

    // Metres, linear across each cell's two triangles. 0 outside the grid.
    float heightAt(PointXZ point) const;

    // The corner with the lowest x and z.
    PointXZ origin() const { return corner; }

    // Metres between neighbouring samples.
    float spacing() const { return sampleSpacing; }

    int numColumns() const { return columns; }
    int numRows() const { return rows; }

private:
    float sample(int column, int row) const;

    PointXZ corner;
    float sampleSpacing = 1.f;
    int columns = 0;
    int rows = 0;
    eacp::Vector<std::int16_t> centimetres;
};
} // namespace blendiny::World
