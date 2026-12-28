#include "TreeCrowns.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Shapes
{
using World::CrownForm;

namespace
{
// Sideways lengths are fractions of the crown's radius, and upright ones of the
// way from the trunk's top to the crown's.
struct Clump
{
    float offset = 0.f;
    float bearing = 0.f;
    float height = 0.5f;
    float radius = 1.f;
    float halfHeight = 0.5f;
};

eacp::Vector<Clump> clumpsOf(CrownForm form)
{
    switch (form)
    {
        case CrownForm::OpenFan:
            return {{0.f, 0.f, 0.34f, 0.5f, 0.34f},
                    {0.42f, 0.2f, 0.6f, 0.58f, 0.3f},
                    {0.42f, 2.2f, 0.68f, 0.58f, 0.28f},
                    {0.42f, 4.4f, 0.56f, 0.58f, 0.32f},
                    {0.06f, 5.3f, 0.77f, 0.5f, 0.23f}};
        case CrownForm::Upright:
            return {{0.f, 0.f, 0.3f, 0.84f, 0.3f},
                    {0.22f, 1.1f, 0.5f, 0.78f, 0.32f},
                    {0.24f, 4.2f, 0.62f, 0.7f, 0.28f},
                    {0.f, 0.f, 0.76f, 0.54f, 0.24f}};
        case CrownForm::Broad:
            return {{0.f, 0.f, 0.37f, 0.74f, 0.37f},
                    {0.36f, 0.4f, 0.48f, 0.64f, 0.37f},
                    {0.36f, 2.5f, 0.55f, 0.64f, 0.35f},
                    {0.36f, 4.6f, 0.44f, 0.64f, 0.35f},
                    {0.07f, 1.5f, 0.74f, 0.66f, 0.26f}};
        case CrownForm::Ordinary:
            break;
    }

    return {{0.f, 0.f, 0.36f, 0.78f, 0.36f},
            {0.3f, 0.6f, 0.44f, 0.7f, 0.33f},
            {0.3f, 2.8f, 0.52f, 0.7f, 0.33f},
            {0.28f, 4.8f, 0.58f, 0.68f, 0.32f},
            {0.f, 0.f, 0.74f, 0.58f, 0.26f}};
}
} // namespace

Vec3 CrownClump::normalAt(const Vec3& point) const
{
    return eacp::Maths::normalize((point - centre) / (extent * extent));
}

float CrownClump::depthOf(const Vec3& point) const
{
    return eacp::Maths::length((point - centre) / extent);
}

eacp::Vector<CrownClump> crownClumpsOf(CrownForm form)
{
    auto limits = treeFormLimits(form);
    auto crownHeight = limits.crownTop - limits.trunkTop;
    auto result = eacp::Vector<CrownClump> {};

    for (auto& clump: clumpsOf(form))
    {
        auto offset = clump.offset * limits.crownRadius;
        auto radius = clump.radius * limits.crownRadius;

        result.add({.centre = {offset * std::cos(clump.bearing),
                               limits.trunkTop + clump.height * crownHeight,
                               offset * std::sin(clump.bearing)},
                    .extent = {radius, clump.halfHeight * crownHeight, radius},
                    .phase = 3.f * clump.bearing + 7.f * clump.height});
    }

    return result;
}

// Darkest where a leaf faces down near the middle of the crown.
float leafShade(const Vec3& position,
                const Vec3& unitNormal,
                const TreeFormLimits& limits)
{
    auto middle = 0.5f * (limits.trunkTop + limits.crownTop);
    auto halfHeight = 0.5f * (limits.crownTop - limits.trunkTop);
    auto fromMiddle = Vec3 {position.x / limits.crownRadius,
                            (position.y - middle) / halfHeight,
                            position.z / limits.crownRadius};

    auto openness = std::min(eacp::Maths::lengthSquared(fromMiddle), 1.f);
    auto upwards = 0.5f + 0.5f * unitNormal.y;

    return std::lerp(0.5f, 1.f, upwards) * std::lerp(0.6f, 1.f, openness);
}

// The radii are from city/trees.js in Blendi's Manhattan, MIT License, Copyright
// (c) 2026 Blendi. See THIRD_PARTY.md.
float trunkRadiusAt(float height)
{
    constexpr auto breastHeight = 1.3f;
    constexpr auto forkHeight = 3.f;

    if (height < breastHeight)
        return std::lerp(0.13f, 0.12f, height / breastHeight);

    auto towardsFork = (height - breastHeight) / (forkHeight - breastHeight);
    return std::lerp(0.12f, 0.1f, std::min(towardsFork, 1.f));
}

float trunkShadeAt(float height, float trunkTop)
{
    constexpr auto shadeUnderCrown = 0.55f;
    auto climbed = std::clamp(height / trunkTop, 0.f, 1.f);
    return std::lerp(1.f, shadeUnderCrown, climbed * climbed);
}

Vec3 directionAround(int step, int numSteps)
{
    auto wrapped = (float) (step % numSteps);
    auto angle = eacp::Maths::twoPi * wrapped / (float) numSteps;
    return {std::cos(angle), 0.f, std::sin(angle)};
}
} // namespace blendiny::Shapes
