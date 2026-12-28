#pragma once

#include "PersonInstance.h"

namespace blendiny::Render
{
// A coat or a skirt that reaches the thighs hangs from the hips as one cloth: its
// front goes with the leg that is ahead, and its back with the one behind.
constexpr bool hasHem(Pedestrians::Outfit outfit)
{
    return outfit == Pedestrians::Outfit::LongCoat
           || outfit == Pedestrians::Outfit::JacketAndSkirt;
}

// These outfits carry no bags, so the hem takes the places of their bones.
inline constexpr auto frontOfHem = Pedestrians::Bone::RightBag;
inline constexpr auto backOfHem = Pedestrians::Bone::LeftBag;

// Metres in the rest pose. The cloth above follows the hips alone.
inline constexpr auto hemTop = 0.924f;

struct HemBones
{
    static HemBones of(const Pedestrians::PersonPose& pose);

    PersonBone front;
    PersonBone back;
};
} // namespace blendiny::Render
