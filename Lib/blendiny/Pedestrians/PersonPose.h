#pragma once

#include "PedestrianAppearance.h"
#include "PersonShape.h"
#include "PersonSkeleton.h"

#include <eacp/Core/Maths/Mat4.h>

namespace blendiny::Pedestrians
{
struct WalkState
{
    static WalkState of(const PedestrianAppearance& person);

    // As PedestrianAppearance::gait.
    float gait = 0.f;

    // Metres per second.
    float pace = 1.24f;

    // From 0, standing with the feet together, to 1, a full stride. Planted feet
    // only keep still on the ground at 1.
    float strideWeight = 1.f;
};

// Takes the rest pose's points to the walking body's. Its origin is on level ground
// below the middle of the body, which faces +z; put Mat4::rotationY(heading) and the
// person's position before these to get to the world.
struct PersonPose
{
    static PersonPose of(const PersonShape& shape, const WalkState& walk);

    const eacp::Maths::Mat4& operator[](Bone bone) const
    {
        return bones[(int) bone];
    }

    eacp::Array<eacp::Maths::Mat4, numBones> bones;
};
} // namespace blendiny::Pedestrians
