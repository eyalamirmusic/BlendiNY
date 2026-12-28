#pragma once

#include "ParkedLooks.h"

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/CarInstance.h>
#include <blendiny/World/CurbFleet.h>

#include <map>

namespace blendiny::City
{
// Collides as its `kind`, but is drawn with its `look`.
struct StandingCar : Traffic::VehicleAppearance
{
    ParkedLook look;
};

// By the tile each car stands in, which is not always its lane's.
using ParkedCars = std::map<World::TileKey, eacp::Vector<StandingCar>>;

// The surveyed cars beside the tiles' and SoHo's lanes, and one in each of those lanes'
// stalls that the survey leaves free. All stand on a road, and none in a building.
// Each looks unlike its neighbours beside the same lane.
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
