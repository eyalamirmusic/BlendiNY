#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

#include <array>

namespace blendiny::Bridges
{
struct QueensboroTower
{
    float station = 0.f;

    // Above sea level.
    float top = 0.f;
};

// From Manhattan to Queens. The middle two stand on Roosevelt Island.
std::array<QueensboroTower, 4> queensboroTowers(const Bridge::Ends& ends);

// Steel towers on two stone piers each, with the piers' footprints. Needs a bridge
// that is cut into pieces already.
void addQueensboroTowers(Bridge& bridge, const World::Terrain& terrain);
} // namespace blendiny::Bridges
