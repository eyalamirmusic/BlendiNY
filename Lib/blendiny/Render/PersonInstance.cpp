#include "PersonInstance.h"

#include "PersonHem.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Render
{
using namespace Pedestrians;
using eacp::Maths::Mat4;

namespace
{
float shownShareAt(float distance)
{
    return std::clamp(
        (personFadeEnd - distance) / (personFadeEnd - personFadeStart), 0.f, 1.f);
}

float nearShareAt(const Vec3& foot, const Vec3& eye)
{
    constexpr auto tallest = 1.9f;
    const auto nearest =
        Vec3 {foot.x, std::clamp(eye.y, foot.y, foot.y + tallest), foot.z};

    const auto share = std::clamp((length(eye - nearest) - personNearFadeEnd)
                                      / (personNearFadeStart - personNearFadeEnd),
                                  0.f,
                                  1.f);
    return share * share * (3.f - 2.f * share);
}

using BonesOfPerson = eacp::Array<PersonBone, numBones>;

BonesOfPerson packedBones(const PersonShape& shape, const PersonPose& pose)
{
    auto bones = BonesOfPerson {};

    for (auto index = 0; index < numBones; ++index)
        bones[index] = PersonBone::from(pose[(Bone) index]);

    if (hasHem(shape.outfit))
    {
        const auto hem = HemBones::of(pose);
        bones[(int) frontOfHem] = hem.front;
        bones[(int) backOfHem] = hem.back;
        return bones;
    }

    if (shape.bagHand != BagHand::Right)
        bones[(int) Bone::RightBag] = {};

    if (shape.bagHand != BagHand::Left)
        bones[(int) Bone::LeftBag] = {};

    return bones;
}

eacp::GPU::UNorm8x4 packedColour(const Vec3& linear)
{
    return eacp::GPU::UNorm8x4::fromFloats(
        std::sqrt(linear.x), std::sqrt(linear.y), std::sqrt(linear.z), 1.f);
}
} // namespace

PersonBone PersonBone::from(const Mat4& matrix)
{
    auto row = [&](int index)
    {
        return eacp::Maths::Vec4 {matrix.at(0, index),
                                  matrix.at(1, index),
                                  matrix.at(2, index),
                                  matrix.at(3, index)};
    };

    return {row(0), row(1), row(2)};
}

void PackedPeople::clear()
{
    instances.clear();
    bodies.clear();
    bones.clear();
    colours.clear();
}

void PackedPeople::add(const PedestrianAppearance& person, const Vec3& eye)
{
    const auto position = Vec3 {person.position.x, person.height, person.position.z};
    const auto distance = length(position - eye);
    const auto shownShare =
        person.opacity * shownShareAt(distance) * nearShareAt(position, eye);

    if (shownShare <= 0.f)
        return;

    const auto shape = PersonShape::from(person.id);
    const auto pose = PersonPose::of(shape, WalkState::of(person));

    instances.add({.position = position,
                   .heading = person.heading,
                   .shownShare = shownShare,
                   .number = (float) instances.size()});

    bodies.add(
        {shape.outfit,
         distance < personFarStart ? PersonDetail::Close : PersonDetail::Far});

    for (const auto& bone: packedBones(shape, pose))
        bones.add(bone);

    for (const auto& colour: shape.colours.values)
        colours.add(packedColour(colour));
}
} // namespace blendiny::Render
