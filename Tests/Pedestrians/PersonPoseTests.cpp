#include <blendiny/Pedestrians/PersonHash.h>
#include <blendiny/Pedestrians/PersonPose.h>
#include <blendiny/Pedestrians/RecordedStride.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace nano;
using namespace blendiny::Pedestrians;

namespace PersonPoseTests
{
using eacp::Maths::Mat4;
using eacp::Maths::transformPoint;
using eacp::Maths::Vec3;

constexpr auto bonesPerSide = (int) Bone::LeftThigh - (int) Bone::RightThigh;
constexpr auto paces = std::array {1.1f, 1.3f, 1.5f, 1.7f};
constexpr auto numSteps = 200;

struct Leg
{
    Vec3 hip;
    Vec3 knee;
    Vec3 ankle;
};

Vec3 pivotOf(const PersonPose& pose, Bone bone, const PersonShape& shape)
{
    return transformPoint(pose[bone], restPivotOf(bone, shape.outfit));
}

Leg legOf(const PersonPose& pose, const PersonShape& shape, bool isLeft)
{
    const auto first = isLeft ? bonesPerSide : 0;
    auto at = [&](Bone bone)
    { return pivotOf(pose, (Bone) ((int) bone + first), shape); };

    return {at(Bone::RightThigh), at(Bone::RightShin), at(Bone::RightShoe)};
}

PersonShape strollerWithPace(std::uint32_t seed, float pace)
{
    auto shape = PersonShape::from(personHash(seed));
    const auto stride = 0.824f + 0.295f * pace + 0.041f;
    shape.stride = std::clamp(stride, 1.228f, 1.465f) * shape.scale;
    return shape;
}

// Every outfit many times, at each pace, all through the walk cycle.
template <typename Check>
void forEveryStep(Check&& checkStep)
{
    for (auto pace: paces)
        for (auto seed = 1u; seed <= 60u; ++seed)
        {
            const auto shape = strollerWithPace(seed, pace);

            for (auto step = 0; step < numSteps; ++step)
            {
                const auto walk = WalkState {(float) step / numSteps, pace, 1.f};
                checkStep(shape, walk, PersonPose::of(shape, walk));
            }
        }
}

// Of a foot on the ground, while the body walks on.
float largestSlide(const PersonShape& shape, float pace, bool isLeft)
{
    constexpr auto lastPlantedPhase = 0.42f;
    constexpr auto numMoments = 84;
    const auto contact = isLeft ? 0.5f : 0.f;

    auto ankleAt = [&](float phase)
    {
        const auto gait = std::fmod(contact + phase, 1.f);
        const auto pose = PersonPose::of(shape, {gait, pace, 1.f});
        auto ankle = legOf(pose, shape, isLeft).ankle;
        ankle.z += phase * shape.stride;
        return ankle;
    };

    const auto planted = ankleAt(0.f);
    auto largest = 0.f;

    for (auto moment = 1; moment <= numMoments; ++moment)
    {
        const auto ankle =
            ankleAt(lastPlantedPhase * (float) moment / (float) numMoments);
        largest =
            std::max(largest, std::hypot(ankle.x - planted.x, ankle.z - planted.z));
    }

    return largest;
}

Mat4 mirrored(const Mat4& matrix)
{
    const auto mirror = Mat4::scale(Vec3 {-1.f, 1.f, 1.f});
    return mirror * matrix * mirror;
}

Bone oppositeOf(Bone bone)
{
    if (bone < Bone::RightThigh)
        return bone;

    return (Bone) ((int) bone
                   + (bone >= Bone::LeftThigh ? -bonesPerSide : bonesPerSide));
}

bool isArmBone(Bone bone)
{
    const auto onSide = (int) std::min(bone, oppositeOf(bone));
    return onSide >= (int) Bone::RightUpperArm && onSide <= (int) Bone::RightBag;
}

auto tPlantedFoot = test("PersonPose/aPlantedFootStaysInPlace") = []
{
    for (auto pace: paces)
    {
        auto largest = 0.f;

        for (auto seed = 1u; seed <= 60u; ++seed)
        {
            const auto shape = strollerWithPace(seed, pace);
            largest = std::max({largest,
                                largestSlide(shape, pace, false),
                                largestSlide(shape, pace, true)});
        }

        check(largest < 0.005f);
    }
};

auto tLegLengths = test("PersonPose/legBonesKeepTheirLength") = []
{
    auto largestError = 0.f;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState&, const PersonPose& pose)
        {
            const auto expected = legBoneLength * shape.scale;

            for (auto isLeft: {false, true})
            {
                const auto leg = legOf(pose, shape, isLeft);
                largestError =
                    std::max({largestError,
                              std::abs(distance(leg.hip, leg.knee) - expected),
                              std::abs(distance(leg.knee, leg.ankle) - expected)});
            }
        });

    check(largestError < 0.0002f);
};

auto tArmLengths = test("PersonPose/armBonesKeepTheirLength") = []
{
    auto largestError = 0.f;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState& walk, const PersonPose& pose)
        {
            const auto start = PersonPose::of(shape, {0.f, walk.pace, 1.f});

            for (auto first: {0, bonesPerSide})
            {
                auto lengthIn = [&](const PersonPose& posed, Bone from)
                {
                    const auto bone = (Bone) ((int) from + first);
                    const auto next = (Bone) ((int) bone + 1);
                    return distance(pivotOf(posed, bone, shape),
                                    pivotOf(posed, next, shape));
                };

                for (auto bone: {Bone::RightUpperArm, Bone::RightForearm})
                    largestError = std::max(
                        largestError,
                        std::abs(lengthIn(pose, bone) - lengthIn(start, bone)));
            }
        });

    check(largestError < 0.0002f);
};

auto tBonesStayJoined = test("PersonPose/bonesStayJoined") = []
{
    auto largestGap = 0.f;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState&, const PersonPose& pose)
        {
            for (auto first: {0, bonesPerSide})
                for (auto bone: {Bone::RightShin,
                                 Bone::RightShoe,
                                 Bone::RightForearm,
                                 Bone::RightHand})
                {
                    const auto child = (Bone) ((int) bone + first);
                    const auto parent = (Bone) ((int) child - 1);
                    const auto pivot = restPivotOf(child, shape.outfit);
                    largestGap =
                        std::max(largestGap,
                                 distance(transformPoint(pose[child], pivot),
                                          transformPoint(pose[parent], pivot)));
                }
        });

    check(largestGap < 0.0002f);
};

auto tKnees = test("PersonPose/kneesOnlyBendForwards") = []
{
    auto furthestBack = 1.f;
    auto deepestBend = 0.f;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState&, const PersonPose& pose)
        {
            for (auto isLeft: {false, true})
            {
                const auto [hip, knee, ankle] = legOf(pose, shape, isLeft);
                const auto down = ankle - hip;
                const auto toKnee = knee - hip;
                const auto forwards = (toKnee.y * down.z - toKnee.z * down.y)
                                      / std::hypot(down.y, down.z);
                furthestBack = std::min(furthestBack, forwards);
                deepestBend = std::max(deepestBend, forwards);
            }
        });

    check(furthestBack > 0.f);
    check(deepestBend > 0.15f);
};

auto tRecordedKnees = test("PersonPose/theSwingingKneeBendsAsRecorded") = []
{
    constexpr auto pace = 1.3f;
    constexpr auto recordedHurry = 0.168f;
    auto largestError = 0.f;

    for (auto seed = 1u; seed <= 60u; ++seed)
    {
        const auto shape = strollerWithPace(seed, pace);

        for (auto step = 0; step <= 20; ++step)
        {
            const auto gait = 0.62f + 0.01f * (float) step;
            const auto pose = PersonPose::of(shape, {gait, pace, 1.f});
            const auto [hip, knee, ankle] = legOf(pose, shape, false);
            const auto bend =
                std::acos(dot(knee - hip, ankle - knee)
                          / (distance(hip, knee) * distance(knee, ankle)));
            const auto recorded = RecordedStride::embedded().inAHurry(
                recordedHurry, gait)[StrideChannel::KneeBend];
            largestError = std::max(largestError, std::abs(bend - recorded));
        }
    }

    check(largestError < 0.15f);
};

auto tMirrored = test("PersonPose/leftEqualsRightHalfACycleLater") = []
{
    auto largestError = 0.f;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState& walk, const PersonPose& pose)
        {
            auto later = walk;
            later.gait = std::fmod(walk.gait + 0.5f, 1.f);
            const auto laterPose = PersonPose::of(shape, later);

            for (auto index = 0; index < numBones; ++index)
            {
                const auto bone = (Bone) index;

                if (shape.bagHand != BagHand::None && isArmBone(bone))
                    continue;

                const auto expected = mirrored(pose[bone]);
                const auto& actual = laterPose[oppositeOf(bone)];

                for (auto value = 0; value < 16; ++value)
                    largestError = std::max(
                        largestError,
                        std::abs(actual.values[value] - expected.values[value]));
            }
        });

    check(largestError < 0.0005f);
};

auto tNoJumps = test("PersonPose/movesWithoutJumps") = []
{
    auto largestStep = 0.f;

    for (auto seed = 1u; seed <= 60u; ++seed)
    {
        const auto shape = strollerWithPace(seed, 1.4f);
        auto before =
            PersonPose::of(shape, {(numSteps - 1.f) / numSteps, 1.4f, 1.f});

        for (auto step = 0; step < numSteps; ++step)
        {
            auto pose = PersonPose::of(shape, {(float) step / numSteps, 1.4f, 1.f});

            for (auto index = 0; index < numBones; ++index)
                largestStep =
                    std::max(largestStep,
                             distance(pivotOf(pose, (Bone) index, shape),
                                      pivotOf(before, (Bone) index, shape)));

            before = pose;
        }
    }

    check(largestStep < 0.04f);
};

auto tArmsAgainstLegs = test("PersonPose/armsSwingAgainstTheLegs") = []
{
    for (auto seed = 1u; seed <= 60u; ++seed)
    {
        const auto shape = strollerWithPace(seed, 1.4f);

        if (shape.bagHand != BagHand::None)
            continue;

        const auto pose = PersonPose::of(shape, {0.f, 1.4f, 1.f});
        check(pivotOf(pose, Bone::RightShoe, shape).z
              > pivotOf(pose, Bone::LeftShoe, shape).z + 0.4f);
        check(pivotOf(pose, Bone::RightHand, shape).z
              < pivotOf(pose, Bone::LeftHand, shape).z - 0.1f);

        const auto restingHand =
            restPivotOf(Bone::LeftHand, shape.outfit).x * shape.width;
        check(pivotOf(pose, Bone::LeftHand, shape).x > 0.8f * restingHand);
        check(pivotOf(pose, Bone::RightHand, shape).x < -0.8f * restingHand);
    }
};

auto tStanding = test("PersonPose/someoneWaitingStandsStill") = []
{
    const auto shape = PersonShape::from(1608645733u);
    auto person = PedestrianAppearance {};
    person.isWaiting = true;
    person.gait = 0.1f;
    const auto early = PersonPose::of(shape, WalkState::of(person));
    person.gait = 0.7f;
    const auto late = PersonPose::of(shape, WalkState::of(person));

    check(early.bones == late.bones);

    const auto left = pivotOf(early, Bone::LeftShoe, shape);
    const auto right = pivotOf(early, Bone::RightShoe, shape);
    check(eacp::Maths::nearlyEqual(left.z, 0.04f * shape.scale));
    check(eacp::Maths::nearlyEqual(right.z, -0.04f * shape.scale));
    check(eacp::Maths::nearlyEqual(left.y, right.y));
};

auto tUpright = test("PersonPose/theHeadStaysAboveTheFeet") = []
{
    auto numWrong = 0;

    forEveryStep(
        [&](const PersonShape& shape, const WalkState&, const PersonPose& pose)
        {
            const auto crown = transformPoint(pose[Bone::Head], {0.f, 1.791f, 0.f});
            const auto isUpright = std::abs(crown.x) < 0.12f
                                   && std::abs(crown.z) < 0.3f
                                   && crown.y > 1.791f * shape.scale * 0.93f
                                   && crown.y < 1.791f * shape.scale;
            numWrong += !isUpright;
        });

    check(numWrong == 0);
};
} // namespace PersonPoseTests
