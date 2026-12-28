// Ported from Manhattan's parts/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "PersonPose.h"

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

    // How far the foot is through its swing: 0 while it is on the ground.
    float swing = 0.f;

    // Ahead of the body, in strides.
    float reach = 0.f;

    float rollForwards = 0.f;
    float ankleHeight = 0.f;
    float pitch = 0.f;
};

FootRoll FootRoll::at(float phase, float strideWeight)
{
    constexpr auto liftOff = 0.556f;
    constexpr auto restingAnkleHeight = 0.064f;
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
        , hipsYaw((0.073f + 0.043f * shape.looseness) * swing)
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
        const auto phase = side == Side::Left ? gait + 0.5f : gait;
        const auto foot = FootRoll::at(phase - std::floor(phase), weight);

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
        const auto sway = -(0.024f + 0.014f * shape.looseness - 0.009f * weight)
                          * weight * std::sin(cycle - 0.092f);
        const auto level =
            0.897f - 0.012f * (1.f - weight)
            - weight * (0.004f + 0.024f * std::cos(2.f * cycle + 0.018f * twoPi));
        const auto roll = supportRoll()
                          - weight * (0.048f + 0.018f * shape.carriage)
                                * std::sin(cycle - 0.0715f);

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

        const auto chest = BoneAngles {
            0.028f + 0.042f * shape.looseness + runnersLean
                + weight * 0.012f * std::sin(nodding - 0.65f),
            -hipsYaw * counterTurn - weight * 0.038f * std::sin(cycle + 0.16f),
            0.52f * supportRoll() + weight * 0.017f * std::sin(cycle - 0.435f)};
        const auto head =
            BoneAngles {0.024f + 0.062f * shape.looseness
                            + weight * 0.006f * std::sin(nodding - 0.2f),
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

        const auto clearsHips = shape.outfit == Outfit::GymClothes ? 0.108f : 0.f;
        return 0.022f + 0.041f * shape.looseness + clearsHips;
    }

    float forearmOutwards(bool carriesBag, float backwards, float trailing) const
    {
        if (carriesBag)
            return 0.091f;

        if (shape.outfit == Outfit::LongCoat)
            return 0.044f;

        const auto clearsHips = shape.outfit == Outfit::GymClothes ? 0.081f : 0.f;
        return 0.006f + 0.022f * backwards - 0.016f * trailing + clearsHips;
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

        const auto upperRoll = upperArmOutwards(carriesBag)
                               + 0.023f * backwards * backwards + 0.013f * trailing;
        const auto lowerRoll = forearmOutwards(carriesBag, backwards, trailing);

        place(upperArm,
              pivotOn(Bone::Chest, upperArm),
              {upperPitch, 0.49f * hipsYaw + 0.032f * sign, sign * upperRoll});
        place(forearm,
              pivotOn(upperArm, forearm),
              {lowerPitch, sign * lowerYaw, sign * lowerRoll});
        place(hand,
              pivotOn(forearm, hand),
              {handPitch, sign * handYaw, sign * (0.044f + 0.047f * trailing)});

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
