#pragma once

#include <cstdint>

namespace blendiny::Pedestrians
{
// Blendi's scrambler of ids and seeds.
std::uint32_t personHash(std::uint32_t value);

// The same as a part of the whole range, from 0 to below 1.
double unitPersonHash(std::uint32_t value);
} // namespace blendiny::Pedestrians
