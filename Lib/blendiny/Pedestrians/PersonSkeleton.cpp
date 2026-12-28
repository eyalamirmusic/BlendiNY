// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PersonSkeleton.h"

namespace blendiny::Pedestrians
{
using eacp::Maths::Vec3;

namespace
{
float shoulderOf(Outfit outfit)
{
    constexpr auto usual = 0.19f;

    if (outfit == Outfit::Backpack)
        return usual * 1.064f;

    return isSlimmer(outfit) || outfit == Outfit::Shorts ? usual * 0.933f : usual;
}

Vec3 leftPivotOf(Bone leftBone, Outfit outfit)
{
    constexpr auto hip = 0.094f;
    const auto shoulder = shoulderOf(outfit);
    const auto hand = shoulder + 0.026f;

    switch (leftBone)
    {
        case Bone::LeftThigh:
            return {hip, 0.924f, 0.f};
        case Bone::LeftShin:
            return {hip, 0.924f - legBoneLength, 0.f};
        case Bone::LeftShoe:
            return {hip, 0.924f - 2.f * legBoneLength, 0.f};
        case Bone::LeftUpperArm:
            return {shoulder, 1.43f, 0.f};
        case Bone::LeftForearm:
            return {hand, 1.177f, 0.f};
        case Bone::LeftHand:
            return {hand, 0.906f, 0.f};
        default:
            return {hand - 0.008f, 0.811f, 0.f};
    }
}
} // namespace

Vec3 restPivotOf(Bone bone, Outfit outfit)
{
    constexpr auto bonesPerSide = (int) Bone::LeftThigh - (int) Bone::RightThigh;

    if (bone == Bone::Hips)
        return {0.f, 0.924f, 0.f};

    if (bone == Bone::Chest)
        return {0.f, 1.076f, 0.f};

    if (bone == Bone::Head)
        return {0.f, 1.506f, 0.022f};

    if (bone >= Bone::LeftThigh)
        return leftPivotOf(bone, outfit);

    const auto left = leftPivotOf((Bone) ((int) bone + bonesPerSide), outfit);
    return {-left.x, left.y, left.z};
}
} // namespace blendiny::Pedestrians
