#pragma once

#include "TreeShapes.h"

namespace blendiny::Shapes
{
// One of the overlapping ellipsoids that make up a crown, in template space.
struct CrownClump
{
    // The unit normal of the ellipsoid through `point`.
    Vec3 normalAt(const Vec3& point) const;

    // 0 at the centre and 1 on the surface.
    float depthOf(const Vec3& point) const;

    Vec3 centre;
    Vec3 extent;

    // Sets one clump's dents apart from another's.
    float phase = 0.f;
};

eacp::Vector<CrownClump> crownClumpsOf(World::CrownForm form);

// The TreeVertex::shade of a leaf.
float leafShade(const Vec3& position,
                const Vec3& unitNormal,
                const TreeFormLimits& limits);

// Metres that a trunk reaches below the ground.
inline constexpr auto rootDepth = 0.115f;

float trunkRadiusAt(float height);
float trunkShadeAt(float height, float trunkTop);

// Level, at an angle that is a share of the whole turn.
Vec3 directionAround(int step, int numSteps);
} // namespace blendiny::Shapes
