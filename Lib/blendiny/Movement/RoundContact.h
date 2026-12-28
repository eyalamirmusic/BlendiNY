#pragma once

#include "Body.h"

namespace blendiny::Movement
{
// contactBetween() for a box and a round body, whose radius is its half width.
std::optional<BodyContact> contactWithRound(const Body& box, const Body& round);
} // namespace blendiny::Movement
