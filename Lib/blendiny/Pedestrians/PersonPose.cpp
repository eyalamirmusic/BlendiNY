// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PersonPose.h"

#include "RecordedStride.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Pedestrians
{
using eacp::Maths::Mat4;
using eacp::Maths::pi;
using eacp::Maths::transformPoint;
using eacp::Maths::twoPi;
using eacp::Maths::Vec3;

namespace
{
// Radians from the direction in which the body faces, not from the parent bone.
// Applied as roll, then pitch, then yaw. A positive pitch turns the top forwards and
// so a hanging limb backwards.
struct BoneAngles
{
    float pitch = 0.f;
    float yaw = 0.f;
    float roll = 0.f;
};

enum class Side
{
    Right,
    Left
};

// +1 to the body's left, as x.
float signOf(Side side)
{
    return side == Side::Left ? 1.f : -1.f;
}

Bone boneOn(Side side, Bone rightBone)
{
    constexpr auto bonesPerSide = (int) Bone::LeftThigh - (int) Bone::RightThigh;
    return side == Side::Left ? (Bone) ((int) rightBone + bonesPerSide) : rightBone;
}

float smoothstep(float from, float to, float value)
{
    const auto part = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return part * part * (3.f - 2.f * part);
}

float mix(float from, float to, float share)
{
    return from + share * (to - from);
}

// Zero for negative values, with the corner rounded over this width. Never less
// than the value itself.
float softPositivePart(float value, float rounding)
{
    return 0.5f * (value + std::sqrt(value * value + rounding * rounding));
}

// The ankle's place and the shoe's turn, for a person at scale 1. Lengths in metres
// except where a comment says otherwise.
struct FootRoll
{
    static FootRoll at(float phase, float strideWeight);

    // The recorded foot would slide on the ground, so it only leads the swing.
    void followRecorded(const StrideMoment& recorded, float phase, float share);

    // How far the foot is through its swing: 0 while it is on the ground.
    float swing = 0.f;

    // Ahead of the body, in strides.
    float reach = 0.f;

    float rollForwards = 0.f;
    float ankleHeight = 0.f;
    float pitch = 0.f;
};

constexpr auto restingAnkleHeight = 0.064f;

FootRoll FootRoll::at(float phase, float strideWeight)
{
    constexpr auto liftOff = 0.556f;
    constexpr auto contactReach = 0.252f;
    constexpr auto ballOfFootBehindToe = 0.167f;

    const auto a = std::clamp((phase - liftOff) / (1.f - liftOff), 0.f, 1.f);
    const auto swung =
        a * a
        * (0.58f * (3.f - 2.f * a) + 0.42f * a * (10.f + a * (-15.f + 6.f * a)));

    const auto heel =
        strideWeight * 0.172f
        * (1.f - smoothstep(0.f, 0.082f, phase) + smoothstep(0.81f, 1.f, a));
    const auto toe = strideWeight * 0.604f * smoothstep(0.428f, 0.585f, phase)
                     * (1.f - smoothstep(0.22f, 0.82f, a));
    const auto rocker = 0.0092f * smoothstep(0.f, 0.163f, toe);

    auto roll = FootRoll {};
    roll.swing = a;
    roll.reach = contactReach - phase + swung;
    roll.rollForwards = ballOfFootBehindToe * (1.f - std::cos(toe));
    roll.ankleHeight = restingAnkleHeight + 0.073f * heel + 0.17f * toe - rocker
                       + 0.048f * strideWeight * std::sin(pi * a);
    roll.pitch = toe - heel;
    return roll;
}

void FootRoll::followRecorded(const StrideMoment& recorded, float phase, float share)
{
    constexpr auto recordedRestingHeight = 0.114f;

    const auto inSwing = share * smoothstep(0.513f, 0.681f, phase)
                         * (1.f - smoothstep(0.89f, 0.998f, phase));
    const auto lift = ankleHeight - restingAnkleHeight;
    const auto recordedLift =
        recorded[StrideChannel::AnkleHeight] - recordedRestingHeight;
    const auto recordedPitch =
        std::clamp(recorded[StrideChannel::ShoePitch], -0.35f, 0.92f);

    reach = mix(reach, recorded[StrideChannel::FootReach], 0.737f * inSwing);
    pitch = mix(pitch, recordedPitch, 0.493f * inSwing);
    ankleHeight =
        restingAnkleHeight
        + mix(lift, std::max(0.834f * lift, recordedLift), 0.515f * inSwing);
}

class Poser
{
public:
    Poser(const PersonShape& shapeToUse, const WalkState& walk)
        : shape(shapeToUse)
        , gait(walk.gait)
        , weight(walk.strideWeight)
        , cycle(twoPi * walk.gait)
        , energy(std::clamp((walk.pace - 1.24f) * 0.83f, -0.16f, 0.41f))
        , swing(walk.strideWeight * std::cos(cycle - 0.193f))
        , hurry(hurryOf(shapeToUse, walk))
        , recordedShare(walk.strideWeight * (0.649f + 0.136f * shape.carriage))
        , recordedRight(RecordedStride::embedded().inAHurry(hurry, gait))
        , recordedLeft(RecordedStride::embedded().inAHurry(hurry, gait + 0.5f))
        , hipsYaw(mix((0.073f + 0.043f * shape.looseness) * swing,
                      recordedRight[StrideChannel::HipsYaw]
                          * (0.948f + 0.208f * shape.looseness),
                      0.727f * recordedShare))
    {
    }

    PersonPose pose()
    {
        const auto rightAnkle = ankleOn(Side::Right);
        const auto leftAnkle = ankleOn(Side::Left);

        placeHips();
        lowerHipsToReach(rightAnkle, leftAnkle);
        placeChestAndHead();
        placeLeg(rightAnkle);
        placeLeg(leftAnkle);
        placeArm(Side::Right);
        placeArm(Side::Left);
        return result;
    }

private:
    struct Ankle
    {
        Side side = Side::Right;
        Vec3 position;
        float shoePitch = 0.f;
    };

    // From 0, the recorded neutral walk, to 1, the rushed one.
    static float hurryOf(const PersonShape& shape, const WalkState& walk)
    {
        return std::clamp(0.102f + 0.299f * (walk.pace - 1.08f)
                              + 0.107f * (shape.carriage - 0.5f),
                          0.032f,
                          0.409f);
    }

    const StrideMoment& recordedOn(Side side) const
    {
        return side == Side::Left ? recordedLeft : recordedRight;
    }

    Mat4& matrixOf(Bone bone) { return result.bones[(int) bone]; }

    Vec3 pivotOn(Bone parent, Bone bone)
    {
        return transformPoint(matrixOf(parent), restPivotOf(bone, shape.outfit));
    }

    void place(Bone bone, const Vec3& pivot, const BoneAngles& angles)
    {
        const auto sinYaw = std::sin(angles.yaw);
        const auto cosYaw = std::cos(angles.yaw);
        const auto sinPitch = std::sin(angles.pitch);
        const auto cosPitch = std::cos(angles.pitch);
        const auto sinRoll = std::sin(angles.roll);
        const auto cosRoll = std::cos(angles.roll);

        const auto xAxis = shape.width
                           * Vec3 {cosYaw * cosRoll + sinYaw * sinPitch * sinRoll,
                                   cosPitch * sinRoll,
                                   cosYaw * sinPitch * sinRoll - sinYaw * cosRoll};
        const auto yAxis = shape.scale
                           * Vec3 {sinYaw * sinPitch * cosRoll - cosYaw * sinRoll,
                                   cosPitch * cosRoll,
                                   sinYaw * sinRoll + cosYaw * sinPitch * cosRoll};
        const auto zAxis =
            shape.scale * Vec3 {sinYaw * cosPitch, -sinPitch, cosYaw * cosPitch};

        const auto rest = restPivotOf(bone, shape.outfit);
        const auto offset = pivot - xAxis * rest.x - yAxis * rest.y - zAxis * rest.z;

        auto& matrix = matrixOf(bone);
        matrix.setColumn(0, {xAxis.x, xAxis.y, xAxis.z, 0.f});
        matrix.setColumn(1, {yAxis.x, yAxis.y, yAxis.z, 0.f});
        matrix.setColumn(2, {zAxis.x, zAxis.y, zAxis.z, 0.f});
        matrix.setColumn(3, {offset.x, offset.y, offset.z, 1.f});
    }

    Ankle ankleOn(Side side) const
    {
        constexpr auto shoeGap = 0.001f;
        constexpr auto standingStagger = 0.04f;

        const auto sign = signOf(side);
        const auto cycles = side == Side::Left ? gait + 0.5f : gait;
        const auto phase = cycles - std::floor(cycles);
        auto foot = FootRoll::at(phase, weight);
        foot.followRecorded(recordedOn(side), phase, recordedShare);

        const auto inwards = weight * (0.0205f + 0.009f * shape.carriage)
                             * (1.f - 1.18f * foot.swing * (1.f - foot.swing));
        const auto outwards = (1.f - weight) * (0.008f + 0.025f * shape.looseness);
        const auto hip = restPivotOf(Bone::LeftThigh, shape.outfit).x;

        const auto ahead = weight * shape.stride * foot.reach
                           + (1.f - weight) * standingStagger * sign * shape.scale
                           + foot.rollForwards * shape.scale;

        return {side,
                {sign * shape.width * (hip + outwards - inwards),
                 foot.ankleHeight * shape.scale + shoeGap,
                 ahead},
                foot.pitch};
    }

    void placeHips()
    {
        const auto recordedSway = recordedRight[StrideChannel::HipsSideways]
                                  * (0.768f + 0.233f * shape.looseness);
        const auto sway =
            weight
            * mix(-(0.024f + 0.014f * shape.looseness - 0.009f * weight)
                      * std::sin(cycle - 0.092f),
                  recordedSway,
                  recordedShare);
        const auto bob = mix(-0.024f * std::cos(2.f * cycle + 0.018f * twoPi),
                             1.397f * recordedRight[StrideChannel::HipsUp] - 0.002f,
                             0.429f * recordedShare);
        const auto level =
            0.897f - 0.012f * (1.f - weight) - weight * (0.004f - bob);
        const auto roll = mix(supportRoll()
                                  - weight * (0.048f + 0.018f * shape.carriage)
                                        * std::sin(cycle - 0.0715f),
                              recordedRight[StrideChannel::HipsRoll],
                              0.548f * recordedShare);

        place(Bone::Hips,
              {sway, level * shape.scale + 0.009f, 0.f},
              {-0.012f, hipsYaw, roll});
    }

    float supportRoll() const { return 0.024f * weight * std::sin(cycle - 0.16f); }

    // The original stretches a leg that is too short for its step instead.
    void lowerHipsToReach(const Ankle& rightAnkle, const Ankle& leftAnkle)
    {
        const auto rounding = 0.01f * shape.scale;
        const auto shortfall =
            std::max(shortfallOf(rightAnkle), shortfallOf(leftAnkle));
        const auto lowering = softPositivePart(shortfall, rounding);

        matrixOf(Bone::Hips).at(3, 1) -= lowering;
    }

    // How far the hip is too high for the leg to reach the ankle; negative when it
    // reaches.
    float shortfallOf(const Ankle& ankle)
    {
        constexpr auto straightestLeg = 0.996f;
        const auto longest = 2.f * straightestLeg * legBoneLength * shape.scale;

        const auto toAnkle =
            ankle.position
            - pivotOn(Bone::Hips, boneOn(ankle.side, Bone::RightThigh));
        const auto reachableDrop = std::sqrt(
            longest * longest - toAnkle.x * toAnkle.x - toAnkle.z * toAnkle.z);
        return -toAnkle.y - reachableDrop;
    }

    void placeLeg(const Ankle& ankle)
    {
        const auto sign = signOf(ankle.side);
        const auto thigh = boneOn(ankle.side, Bone::RightThigh);
        const auto shin = boneOn(ankle.side, Bone::RightShin);
        const auto shoe = boneOn(ankle.side, Bone::RightShoe);

        const auto hip = pivotOn(Bone::Hips, thigh);
        const auto toAnkle = ankle.position - hip;
        const auto legLength = 2.f * legBoneLength * shape.scale;
        const auto forwardsLength = std::hypot(toAnkle.y, toAnkle.z);
        const auto sideways = toAnkle.x / legLength;

        const auto roll = std::asin(sideways);
        const auto pitch = std::atan2(-toAnkle.z, -toAnkle.y);
        const auto bend =
            std::acos(std::min(1.f, forwardsLength / (legLength * std::cos(roll))));

        const auto toesOut =
            0.071f + (1.f - weight) * (0.024f + 0.103f * shape.looseness);

        place(thigh, hip, {pitch - bend, 0.f, roll});
        place(shin, pivotOn(thigh, shin), {pitch + bend, 0.f, roll});
        place(shoe, pivotOn(shin, shoe), {ankle.shoePitch, sign * toesOut, 0.f});
    }

    void placeChestAndHead()
    {
        const auto nodding = 2.f * cycle;
        const auto runnersLean = isRunner(shape.outfit) ? 0.086f : 0.f;
        const auto counterTurn =
            0.824f + 0.255f * shape.looseness + 0.236f * shape.carriage;

        const auto carriesNothing = shape.bagHand == BagHand::None;
        const auto freeArmsTurn = carriesNothing
                                      ? weight * (0.023f + 0.021f * shape.carriage)
                                            * std::cos(cycle - 0.321f)
                                      : 0.f;

        const auto chest = BoneAngles {
            0.028f + 0.042f * shape.looseness + runnersLean
                + weight * 0.012f * std::sin(nodding - 0.65f)
                + 0.54f * recordedShare * recordedRight[StrideChannel::BackPitch],
            mix(-hipsYaw * counterTurn - weight * 0.038f * std::sin(cycle + 0.16f),
                1.23f * recordedRight[StrideChannel::ChestYaw],
                0.614f * recordedShare)
                - freeArmsTurn,
            mix(0.52f * supportRoll() + weight * 0.017f * std::sin(cycle - 0.435f),
                recordedRight[StrideChannel::ChestRoll],
                0.577f * recordedShare)};
        const auto head = BoneAngles {
            0.024f + 0.062f * shape.looseness
                + weight * 0.006f * std::sin(nodding - 0.2f)
                + 0.58f * recordedShare * recordedRight[StrideChannel::HeadPitch],
            weight * 0.023f * std::sin(cycle - 0.6f),
            -0.48f * supportRoll()};

        place(Bone::Chest, pivotOn(Bone::Hips, Bone::Chest), chest);

        constexpr auto neckSettles = 0.012f;
        auto neck = pivotOn(Bone::Chest, Bone::Head);
        neck.y -= neckSettles * shape.scale;
        place(Bone::Head, neck, head);
    }

    bool carriesBagOn(Side side) const
    {
        return shape.bagHand
               == (side == Side::Left ? BagHand::Left : BagHand::Right);
    }

    float elbowBend(bool carriesBag) const
    {
        if (carriesBag)
            return 0.089f;

        if (isRunner(shape.outfit))
            return 0.263f + 0.415f * energy;

        return shape.outfit == Outfit::Backpack
                   ? 0.207f
                   : 0.171f + 0.124f * shape.looseness + 0.152f * energy;
    }

    float upperArmOutwards(bool carriesBag) const
    {
        if (carriesBag)
            return shape.outfit == Outfit::Suit      ? 0.209f
                   : shape.outfit == Outfit::ToteBag ? 0.243f
                                                     : 0.207f;

        if (shape.outfit == Outfit::LongCoat)
            return 0.068f;

        if (shape.outfit == Outfit::Backpack)
            return 0.062f;

        return 0.022f + 0.041f * shape.looseness;
    }

    float forearmOutwards(bool carriesBag, float backwards, float trailing) const
    {
        if (carriesBag)
            return 0.091f;

        if (shape.outfit == Outfit::LongCoat)
            return 0.044f;

        return 0.006f + 0.022f * backwards - 0.016f * trailing;
    }

    struct ArmAngles
    {
        float upperPitch = 0.f;
        float lowerPitch = 0.f;
        float handPitch = 0.f;
        float upperOutwards = 0.f;
        float lowerOutwards = 0.f;
    };

    // The recorded arms swing less than most people's, so the shoulder adds to them.
    ArmAngles
        followRecordedArm(const ArmAngles& arm, Side side, float backwards) const
    {
        constexpr auto straightestElbow = 0.063f;
        constexpr auto elbowRounding = 0.04f;

        const auto& recorded = recordedOn(side);
        const auto follow = weight * recordedShare;
        const auto following = signOf(side) * weight * std::sin(cycle - 0.503f);
        const auto swingsAhead = weight * smoothstep(-0.03f, 0.88f, -backwards);
        const auto shoulderSwing =
            0.079f + 0.042f * shape.looseness + 0.071f * hurry;

        const auto upperPitch =
            mix(arm.upperPitch,
                recorded[StrideChannel::UpperArmPitch] + 0.052f * shape.carriage,
                0.794f * follow)
            + weight * (shoulderSwing * backwards + 0.037f * following - 0.036f);

        const auto recovery =
            weight * (0.079f + 0.088f * backwards + 0.021f * following);
        const auto recordedLower = std::min(upperPitch - 0.052f,
                                            recorded[StrideChannel::ForearmPitch]
                                                - 0.117f * shape.carriage);
        const auto freeLower =
            mix(arm.lowerPitch, recordedLower, 0.79f * follow) + recovery;
        const auto overextension = freeLower - (upperPitch - straightestElbow);

        const auto recordedLowerOutwards = std::clamp(
            recorded[StrideChannel::ForearmOutwards] + 0.132f * swingsAhead,
            -0.087f,
            0.174f);
        const auto recordedUpperOutwards = std::clamp(
            recorded[StrideChannel::UpperArmOutwards] - 0.095f, 0.016f, 0.158f);

        return {.upperPitch = upperPitch,
                .lowerPitch =
                    freeLower
                    - weight * softPositivePart(overextension, elbowRounding),
                .handPitch =
                    mix(arm.handPitch,
                        recorded[StrideChannel::PalmPitch] - 0.092f * shape.carriage,
                        0.846f * follow)
                    + recovery + 0.093f * weight * following,
                .upperOutwards =
                    mix(arm.upperOutwards, recordedUpperOutwards, 0.445f * follow),
                .lowerOutwards =
                    mix(arm.lowerOutwards, recordedLowerOutwards, 0.479f * follow)};
    }

    void placeArm(Side side)
    {
        const auto sign = signOf(side);
        const auto upperArm = boneOn(side, Bone::RightUpperArm);
        const auto forearm = boneOn(side, Bone::RightForearm);
        const auto hand = boneOn(side, Bone::RightHand);
        const auto bag = boneOn(side, Bone::RightBag);

        const auto carriesBag = carriesBagOn(side);
        const auto amount = carriesBag ? 0.092f : shape.armSwing;
        const auto load = carriesBag ? 0.82f : 1.f;

        // From -1 to 1. The second one follows a little later.
        const auto backwards = -sign * swing;
        const auto trailing = sign * weight * std::sin(cycle - 0.404f);

        const auto bend = elbowBend(carriesBag);
        const auto sweep =
            backwards + 0.081f * weight * std::cos(2.f * cycle - 0.05f);
        const auto upperPitch =
            amount * sweep * (1.f + 0.43f * energy) + 0.47f * bend;
        const auto lowerPitch = upperPitch - bend - 0.132f
                                + 0.147f * backwards * load
                                - 0.063f * backwards * backwards - 0.088f * trailing;
        const auto handPitch = lowerPitch + 0.079f
                               + 0.081f * sign * weight * std::cos(cycle - 0.51f)
                               - 0.062f * trailing;

        const auto lowerYaw =
            carriesBag ? -0.028f + 0.061f * backwards : -0.133f + 0.084f * backwards;
        const auto handYaw = carriesBag
                                 ? -0.062f + 0.049f * backwards + 0.046f * trailing
                                 : -0.193f + 0.112f * backwards + 0.085f * trailing;

        auto arm = ArmAngles {upperPitch,
                              lowerPitch,
                              handPitch,
                              upperArmOutwards(carriesBag),
                              forearmOutwards(carriesBag, backwards, trailing)};

        if (!carriesBag)
            arm = followRecordedArm(arm, side, backwards);

        const auto clearsHips = shape.outfit == Outfit::GymClothes;
        const auto upperRoll = arm.upperOutwards + 0.023f * backwards * backwards
                               + 0.013f * trailing + (clearsHips ? 0.108f : 0.f);
        const auto lowerRoll = arm.lowerOutwards + (clearsHips ? 0.081f : 0.f);

        place(upperArm,
              pivotOn(Bone::Chest, upperArm),
              {arm.upperPitch, 0.49f * hipsYaw + 0.032f * sign, sign * upperRoll});
        place(forearm,
              pivotOn(upperArm, forearm),
              {arm.lowerPitch, sign * lowerYaw, sign * lowerRoll});
        place(hand,
              pivotOn(forearm, hand),
              {arm.handPitch, sign * handYaw, sign * (0.044f + 0.047f * trailing)});

        if (carriesBag)
            place(bag, pivotOn(hand, bag), bagAngles(sign, trailing));
        else
            matrixOf(bag) = matrixOf(hand);
    }

    BoneAngles bagAngles(float sign, float trailing) const
    {
        const auto clearsKnee = shape.outfit == Outfit::Suit ? 0.052f : 0.069f;
        return {0.097f * sign * weight * std::sin(cycle - 0.86f),
                0.072f * weight * std::sin(cycle),
                sign * clearsKnee + 0.017f * trailing};
    }

    const PersonShape& shape;
    float gait;
    float weight;
    float cycle;
    float energy;
    float swing;
    float hurry;
    float recordedShare;
    StrideMoment recordedRight;
    StrideMoment recordedLeft;
    float hipsYaw;
    PersonPose result;
};
} // namespace

WalkState WalkState::of(const PedestrianAppearance& person)
{
    return {.gait = person.gait,
            .pace = person.pace,
            .strideWeight = person.isWaiting ? 0.f : person.strideWeight};
}

PersonPose PersonPose::of(const PersonShape& shape, const WalkState& walk)
{
    return Poser {shape, walk}.pose();
}
} // namespace blendiny::Pedestrians
