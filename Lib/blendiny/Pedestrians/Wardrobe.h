#pragma once

#include "Outfit.h"
#include "PersonColours.h"

#include <blendiny/Traffic/LaneRandom.h>

#include <cstdint>

namespace blendiny::Pedestrians
{
// Bits that choose a person's looks without using up their random numbers.
struct LookBits
{
    static LookBits from(std::uint32_t id);

    std::uint32_t look = 0;
    std::uint32_t dye = 0;
    std::uint32_t features = 0;
    std::uint32_t clothes = 0;
    std::uint32_t habits = 0;
};

// Takes the numbers that follow the outfit and the delay.
PersonColours
    drawColours(Outfit outfit, const LookBits& bits, Traffic::LaneRandom& random);
} // namespace blendiny::Pedestrians
