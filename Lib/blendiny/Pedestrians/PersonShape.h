#pragma once

#include "Outfit.h"
#include "PersonColours.h"

#include <cstdint>

namespace blendiny::Pedestrians
{
// What a person keeps for life: the same id always gives the same person.
struct PersonShape
{
    static PersonShape from(std::uint32_t id);

    // PedestrianAppearance::gait, from WalkerPose::metresWalked.
    float gaitAfter(double metresWalked) const;

    Outfit outfit = Outfit::CapAndJacket;
    PersonColours colours;

    // Some people leave the bag of their outfit at home.
    BagHand bagHand = BagHand::None;

    // Of the skeleton's heights and depths, and of its widths.
    float scale = 1.f;
    float width = 1.f;

    // Metres per second where nothing else sets the pace.
    float speed = 1.24f;

    // Metres in a full cycle of two steps.
    float stride = 1.3f;

    float armSwing = 0.3f;

    // Where in the walk cycle the person starts, from 0 to below 1.
    float startGait = 0.f;

    // Habits, from 0 to 1.
    float looseness = 0.5f;
    float carriage = 0.5f;
};
} // namespace blendiny::Pedestrians
