#pragma once

#include "ActiveRoads.h"
#include "Fleet.h"
#include "MotionPlan.h"

#include <blendiny/World/Terrain.h>

#include <optional>

namespace blendiny::Traffic
{
// The car that the player drives or has parked, or another that is not part of the
// traffic but in its way. Metres and seconds.
struct PlayerCar
{
    // The middle of the car.
    World::PointXZ position;

    // Of length 1, towards the car's front.
    World::PointXZ forward {0.f, -1.f};

    // Of the middle of the car, so it points backwards in reverse.
    World::PointXZ velocity;

    double length = 0.0;
    double width = 0.0;

    // World height of the road under the car.
    float roadHeight = 0.f;
};

struct PlayerCarAhead
{
    // The gap ends where the vehicle must stand. The speed is along its path.
    Leader leader;

    // What is left of the gap once every vehicle in between has stopped behind the
    // player's car. Only for one that stands or crawls.
    std::optional<double> roomToStand;
};

// Looks along the vehicle's own path. Reads the fleet's roads, so call it before any
// vehicle of the step has moved.
std::optional<PlayerCarAhead> findPlayerCar(const Fleet& fleet,
                                            const ActiveRoads& roads,
                                            const World::Terrain& terrain,
                                            VehicleIndex follower,
                                            const PlayerCar& car);

// Whether it stands where a vehicle of that size would, or right ahead or behind.
bool isInTheWay(const PlayerCar& car, const RoadPose& pose, const VehicleSize& size);
} // namespace blendiny::Traffic
