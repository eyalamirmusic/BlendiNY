#pragma once

#include "AvenueLanes.h"
#include "Tile.h"

#include <blendiny/GameData/GameData.h>

#include <string_view>

namespace blendiny::World
{
// Each row belongs to one lane of `tiles`, and is dropped when that lane is missing
// or starts elsewhere. All throw std::runtime_error on malformed input. The embedded
// ones also close the lanes that run through a bridge's piers.
AvenueLanes embeddedAvenueLanes(const eacp::Vector<Tile>& tiles);
AvenueLanes decodeAvenueLanes(GameData::Bytes gzipMember,
                              const eacp::Vector<Tile>& tiles);
AvenueLanes parseAvenueLanes(std::string_view json, const eacp::Vector<Tile>& tiles);
} // namespace blendiny::World
