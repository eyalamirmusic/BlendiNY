#pragma once

#include "Tile.h"

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
// How old and how worn the city's asphalt is, at points 10 m apart. Row by row,
// from the lowest x and z.
struct PavementSurvey
{
    static constexpr auto spacing = 10;
    static constexpr auto spacesPerTile = TileKey::sizeInMetres / spacing;

    // Where nobody looked.
    static constexpr auto unsurveyed = std::uint8_t {0x88};

    // From wearing.bin once inflated. Throws std::runtime_error when malformed.
    static PavementSurvey parse(GameData::Bytes records);

    static PavementSurvey embedded();

    std::uint8_t at(int column, int row) const;

    // The upper four bits are the age, up to 15 for grey and long oxidised. The
    // lower four are the wear, up to 15 for badly cracked.
    eacp::Vector<std::uint8_t> ageAndWear;

    int columns = 0;
    int rows = 0;
    PointXZ origin;
};
} // namespace blendiny::World
