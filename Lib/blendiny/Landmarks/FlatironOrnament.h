#pragma once

#include "Landmark.h"
#include "RoundedPlan.h"

namespace blendiny::Landmarks
{
struct ArchedOpenings
{
    // Metres.
    float width = 0.f;
    float springing = 0.f;

    // Of its piers.
    float bottom = 0.f;
    float top = 0.f;

    // One entry per side of the plan.
    eacp::Vector<int> baysPerSide;
};

// The cornices, arches, parapet and crest, around an axis at the local origin.
// The prow is the plan's last corner.
eacp::Vector<Solid> flatironOrnament(const RoundedPlan& plan,
                                     const ArchedOpenings& arcade);
} // namespace blendiny::Landmarks
