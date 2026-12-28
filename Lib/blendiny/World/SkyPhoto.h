#pragma once

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
// The sky above the horizon as photographed: a column for each compass direction
// and a row for each height, from straight up in row 0 down to the horizon.
struct SkyPhoto
{
    // Throws std::runtime_error unless this is a whole daylight.bin.
    static SkyPhoto decode(GameData::Bytes file);

    static SkyPhoto embedded();

    static constexpr auto bytesPerTexel = 4;

    int width = 0;
    int height = 0;

    // Where the photographed sun is.
    int sunColumn = 0;
    int sunRow = 0;

    // Red, green, blue and an unused 255, each colour the logarithm of its
    // radiance.
    eacp::Vector<std::uint8_t> texels;
};
} // namespace blendiny::World
