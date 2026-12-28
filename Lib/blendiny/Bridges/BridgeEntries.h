#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

namespace blendiny::Bridges
{
Bridge williamsburg(const World::Terrain& terrain);
Bridge queensboro(const World::Terrain& terrain);
Bridge georgeWashington(const World::Terrain& terrain);
Bridge brooklyn(const World::Terrain& terrain);
} // namespace blendiny::Bridges
