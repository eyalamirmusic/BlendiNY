#pragma once

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
// The caller checks that the value lies inside `bytes`.
inline std::uint16_t readLittleEndian16(GameData::Bytes bytes, int offset)
{
    return (std::uint16_t) (bytes[offset] | bytes[offset + 1] << 8);
}

inline std::uint32_t readLittleEndian32(GameData::Bytes bytes, int offset)
{
    auto low = (std::uint32_t) readLittleEndian16(bytes, offset);
    auto high = (std::uint32_t) readLittleEndian16(bytes, offset + 2);

    return low | high << 16;
}
} // namespace blendiny::World
