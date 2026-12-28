#pragma once

#include "Tile.h"

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
// Both are safe to call from any thread, and throw std::runtime_error naming the
// tile on malformed input. Members that Tile has no field for are skipped.
Tile decodeTile(TileKey key, GameData::Bytes gzipMember);
Tile parseTile(TileKey key, std::string_view json);
} // namespace blendiny::World
