#pragma once

#include "Outfit.h"

#include <eacp/Core/Maths/Vec.h>

namespace blendiny::Pedestrians
{
// In Blendi's order.
enum class Bone
{
    Hips,
    Chest,
    Head,
    RightThigh,
    RightShin,
    RightShoe,
    RightUpperArm,
    RightForearm,
    RightHand,
    RightBag,
    LeftThigh,
    LeftShin,
    LeftShoe,
    LeftUpperArm,
    LeftForearm,
    LeftHand,
    LeftBag
};

constexpr auto numBones = 17;

// A thigh and a shin are this long, from hip to knee and from knee to ankle.
constexpr auto legBoneLength = 0.43f;

// Where a bone turns, in the rest pose at scale 1: standing with the arms down,
// facing +z, with the body's left at +x and the ground at y = 0. Metres.
eacp::Maths::Vec3 restPivotOf(Bone bone, Outfit outfit);
} // namespace blendiny::Pedestrians
