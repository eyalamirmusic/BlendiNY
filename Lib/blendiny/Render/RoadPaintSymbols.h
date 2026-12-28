#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <cstdint>

namespace blendiny::Render
{
// What a stroke shows within its rectangle.
enum class RoadPaintSymbol : std::uint8_t
{
    // All of the rectangle.
    None,

    BikeAndArrow,
    BikeAndChevrons,
    BusOnly
};

inline constexpr auto numRoadPaintSymbols = 4;
inline constexpr auto roadPaintSymbolPixels = 256;

// Every symbol's coverage, one byte a pixel, in the order of the enum. Each is a
// square as a driver sees it: row 0 is the farthest ahead and column 0 is on the
// left.
eacp::Vector<std::uint8_t> roadPaintSymbolImages();
} // namespace blendiny::Render
