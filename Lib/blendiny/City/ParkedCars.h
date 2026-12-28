#pragma once

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/CarInstance.h>
#include <blendiny/World/CurbFleet.h>

#include <map>

namespace blendiny::City
{
// By the tile each car stands in, which is not always its lane's.
using ParkedCars =
    std::map<World::TileKey, eacp::Vector<Traffic::VehicleAppearance>>;

// The surveyed cars beside the tiles' lanes, and one in each of the lanes' own
// stalls that the survey leaves free. All stand on a road, and none in a building.
// SoHo's surveyed cars are missing, because no tile has their lanes.
ParkedCars parkedCarsOf(const eacp::Vector<World::Tile>& tiles,
                        const World::CurbFleet& survey,
                        const Movement::CollisionWorld& world);

// For CollisionWorld::setParkedBodies(). Their ids count from 1, in the order of
// carInstancesOf().
eacp::Vector<Movement::Body> bodiesOf(const ParkedCars& cars);

// For CarRenderer::setParkedCars(), with their lamps off.
eacp::Vector<eacp::Vector<Render::CarInstance>>
    carInstancesOf(const ParkedCars& cars);
} // namespace blendiny::City
