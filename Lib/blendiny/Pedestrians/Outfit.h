#pragma once

namespace blendiny::Pedestrians
{
// In Blendi's order.
enum class Outfit
{
    CapAndJacket,
    ToteBag,
    Backpack,
    LongCoat,
    Suit,
    JacketAndSkirt,
    Shorts,
    GymClothes,
    CapAndBag
};

constexpr auto numOutfits = 9;

// These have a narrower build and are smaller.
constexpr bool isSlimmer(Outfit outfit)
{
    return (int) outfit % 2 == 1;
}

constexpr bool isRunner(Outfit outfit)
{
    return outfit == Outfit::Shorts || outfit == Outfit::GymClothes;
}

enum class BagHand
{
    None,
    Left,
    Right
};
} // namespace blendiny::Pedestrians
