#pragma once

#include "Common.h"

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Pedestrians/SohoLoops.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

namespace PedestriansTests
{
using eacp::LOG;

inline const blendiny::Movement::CollisionWorld& sohoWorld()
{
    static const auto world = blendiny::Movement::CollisionWorld::ofCity(
        cityTiles(), blendiny::World::CityPlan::embedded());
    return world;
}

inline const blendiny::Pedestrians::SidewalkRoutes& sohoRoutes()
{
    static const auto routes = blendiny::Pedestrians::SidewalkRoutes {
        cityTiles(), blendiny::World::Soho::embedded(), sohoWorld().getFootprints()};
    return routes;
}

// SoHo's loops go from here to the end of sohoRoutes(), two for each block.
inline int firstSohoLoop()
{
    return cityRoutes().getRoutes().size();
}
} // namespace PedestriansTests
