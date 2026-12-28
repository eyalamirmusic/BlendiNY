// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PersonShape.h"

#include "Wardrobe.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Pedestrians
{
namespace
{
// Of the skeleton at scale 1.
constexpr auto standingHeight = 1.791;

BagHand bagHandOf(Outfit outfit, std::uint32_t dye)
{
    const auto goesWithoutBag = dye % 11 < (outfit == Outfit::ToteBag ? 5u : 4u);

    if (goesWithoutBag)
        return BagHand::None;

    if (outfit == Outfit::Suit)
        return BagHand::Right;

    return outfit == Outfit::ToteBag || outfit == Outfit::CapAndBag ? BagHand::Left
                                                                    : BagHand::None;
}

float unitByte(std::uint32_t bits)
{
    return (float) (bits & 255) / 255.f;
}
} // namespace

PersonShape PersonShape::from(std::uint32_t id)
{
    auto random = Traffic::LaneRandom::withSeed(id);
    const auto bits = LookBits::from(id);

    auto shape = PersonShape {};
    shape.outfit = (Outfit) (int) (random.next() * numOutfits);
    [[maybe_unused]] const auto delay = random.next();

    shape.colours = drawColours(shape.outfit, bits, random);
    shape.bagHand = bagHandOf(shape.outfit, bits.dye);
    shape.looseness = unitByte(bits.look >> 13);
    shape.carriage = unitByte(bits.habits);

    const auto smallestHeight = isSlimmer(shape.outfit) ? 1.565 : 1.679;
    const auto scale = smallestHeight / standingHeight + 0.107 * random.next();
    const auto width = scale * (0.842 + 0.228 * random.next());

    const auto slowest = isRunner(shape.outfit) ? 1.45 : 1.12;
    const auto speed = slowest + 0.356 * random.next();
    const auto stride = 0.824 + 0.295 * speed + 0.082 * random.next();

    shape.scale = (float) scale;
    shape.width = (float) width;
    shape.speed = (float) speed;
    shape.stride = (float) (std::clamp(stride, 1.228, 1.465) * scale);
    shape.armSwing = (float) (0.26 + 0.127 * random.next());
    shape.startGait = (float) random.next();
    return shape;
}

float PersonShape::gaitAfter(double metresWalked) const
{
    const auto cycles = startGait + metresWalked / stride;
    const auto gait = (float) (cycles - std::floor(cycles));
    return gait < 1.f ? gait : 0.f;
}
} // namespace blendiny::Pedestrians
