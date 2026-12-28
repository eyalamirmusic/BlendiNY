#pragma once

#include <blendiny/GameData/GameData.h>

namespace blendiny::World
{
// No deflate stream inflates to more than this many times its size.
constexpr auto largestDeflateRatio = std::uint64_t {1032};

// Exactly one zlib stream that inflates to `inflatedSize` bytes. Throws
// std::runtime_error on anything else, a wrong checksum included, and never
// allocates more than a stream of this size could fill.
eacp::Vector<std::uint8_t> inflateZlib(GameData::Bytes stream, int inflatedSize);
} // namespace blendiny::World
