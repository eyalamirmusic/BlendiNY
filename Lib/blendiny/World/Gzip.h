#pragma once

#include <blendiny/GameData/GameData.h>

#include <string>

namespace blendiny::World
{
// Exactly one gzip member with no optional header fields. Throws
// std::runtime_error on anything else, a wrong checksum included.
std::string inflateGzip(GameData::Bytes member);
} // namespace blendiny::World
