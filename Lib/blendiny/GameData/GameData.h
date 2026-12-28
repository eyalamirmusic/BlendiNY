#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <cstdint>
#include <string>

namespace blendiny::GameData
{
using Bytes = eacp::Span<const std::uint8_t>;

// Named by path in Blendi's repository, such as "data/world.pak". The bytes stay
// valid until the program exits; an unknown name throws std::runtime_error.
Bytes get(const std::string& name);

bool contains(const std::string& name);
} // namespace blendiny::GameData
