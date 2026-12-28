#include "PersonHem.h"

#include <algorithm>

namespace blendiny::Render
{
using namespace Pedestrians;
using eacp::Maths::Mat4;
using eacp::Maths::Vec4;

namespace
{
Vec3 columnOf(const Mat4& matrix, int column)
{
    return {matrix.at(column, 0), matrix.at(column, 1), matrix.at(column, 2)};
}

// Metres that the thigh is ahead of the hip for each metre below it.
float slopeOf(const Mat4& thigh, const Mat4& hips)
{
    constexpr auto steepest = 1.5f;
    constexpr auto leastDrop = 0.01f;
    const auto up = columnOf(thigh, 1);
    const auto drop = std::max(dot(up, columnOf(hips, 1)), leastDrop);
    return std::clamp(-dot(up, columnOf(hips, 2)) / drop, -steepest, steepest);
}

Vec4 slanted(const Vec4& row, float slope)
{
    return {row.x, row.y - slope * row.z, row.z, row.w + slope * hemTop * row.z};
}

PersonBone slanted(const PersonBone& hips, float slope)
{
    return {slanted(hips.x, slope), slanted(hips.y, slope), slanted(hips.z, slope)};
}
} // namespace

HemBones HemBones::of(const PersonPose& pose)
{
    const auto& hips = pose[Bone::Hips];
    const auto right = slopeOf(pose[Bone::RightThigh], hips);
    const auto left = slopeOf(pose[Bone::LeftThigh], hips);
    const auto packedHips = PersonBone::from(hips);

    return {.front = slanted(packedHips, std::max({right, left, 0.f})),
            .back = slanted(packedHips, std::min({right, left, 0.f}))};
}
} // namespace blendiny::Render
