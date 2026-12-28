#pragma once

#include "Points.h"

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
enum class BakedMapKind
{
    // One byte: the height of the roofs, 0 on streets. See BakedMap::heightOf().
    RoofHeights,

    // One byte: how high the afternoon shadow of the city reaches, likewise.
    ShadowHeights,

    // Four bytes: light reflected by sunlit walls, for three heights above the
    // ground. Their slices lie side by side, the lowest first.
    BouncedLight
};

// Square cells over the world's x and z. Column 0 has the lowest x, and row 0 the
// lowest z, which is the far north.
struct BakedGrid
{
    int numSlices() const;
    int bytesPerTexel() const;

    // Metres that all columns and all rows cover. With several slices, only the
    // first lies where it belongs in the world.
    PointXZ extent() const;

    BakedMapKind kind = BakedMapKind::RoofHeights;

    // Columns of all slices together.
    int columns = 0;
    int rows = 0;

    // The corner with the lowest x and z.
    PointXZ origin {};

    // Metres.
    float cellSize = 0.f;

    // What the light of a BouncedLight texel is multiplied by.
    float scale = 1.f;
};

// A picture of the city from above that Blendi computed in advance.
struct BakedMap
{
    // Throws std::runtime_error unless this is a whole airmap.bin, sun.bin or
    // radiance.bin.
    static BakedMap decode(GameData::Bytes file);

    static BakedMap embeddedRoofHeights();
    static BakedMap embeddedBouncedLight();

    static constexpr auto greatestHeight = 600.f;

    // Metres above sea level.
    static constexpr float heightOf(std::uint8_t texel)
    {
        auto share = (float) texel / 255.f;
        return greatestHeight * share * share;
    }

    BakedGrid grid;

    // Row by row.
    eacp::Vector<std::uint8_t> texels {};
};
} // namespace blendiny::World
