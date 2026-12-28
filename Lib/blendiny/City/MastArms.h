#pragma once

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/SignalInstance.h>

#include <map>

namespace blendiny::City
{
// The long arm of one pole, which holds one of its heads above the road.
struct PlannedMastArm
{
    int head = 0;

    // As SignalHead::reach.
    float reach = 0.f;
    Render::MastArm arm;
};

// By the poles of the tiles, which must outlive it.
using MastArms = std::map<const World::Furniture*, PlannedMastArm>;

// Arms wherever one fits over the road, clear of trees, poles and other arms. Each
// approach to a junction gets its first before any gets a second.
MastArms planMastArms(const eacp::Vector<World::Tile>& tiles,
                      const Movement::CollisionWorld& world);
} // namespace blendiny::City
