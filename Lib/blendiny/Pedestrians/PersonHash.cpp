// Ported from Manhattan's city/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PersonHash.h"

namespace blendiny::Pedestrians
{
std::uint32_t personHash(std::uint32_t value)
{
    value = (value ^ (value >> 16)) * 0x7feb352du;
    value = (value ^ (value >> 15)) * 0x846ca68bu;
    return value ^ (value >> 16);
}

double unitPersonHash(std::uint32_t value)
{
    return personHash(value) / 4294967296.0;
}
} // namespace blendiny::Pedestrians
