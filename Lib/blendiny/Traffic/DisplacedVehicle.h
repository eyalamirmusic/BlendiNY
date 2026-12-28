#pragma once

#include "ActiveRoads.h"
#include "MotionPlan.h"
#include "PlayerCar.h"
#include "VehicleAppearance.h"

namespace blendiny::Traffic
{
// One that a hit has knocked off its lane. Its place in the fleet follows it along
// the lane, so that its queue and its junction still count with it.
struct DisplacedVehicle
{
    // The vehicle's own.
    int number = 0;

    // Where it really is, and what the others drive around or wait for.
    PlayerCar body;

    // The nearest point of its lane.
    RoadPose lane;

    // What the rules of the lane allow it, in metres per second.
    double wantedSpeed = 0.0;
};

// Moves the vehicle's place along the lane to where its body is.
void followBody(Vehicle& vehicle,
                DisplacedVehicle& displaced,
                const ActiveRoads& roads);

// Plays one step of the lane's rules, which only tell the vehicle what to aim for.
void followBody(Vehicle& vehicle,
                DisplacedVehicle& displaced,
                const MotionPlan& plan,
                const ActiveRoads& roads,
                double seconds);

// Puts what is drawn where the body is.
void showBody(VehicleAppearance& appearance,
              const DisplacedVehicle& displaced,
              const World::Terrain& terrain);

// Between a stop line and the end of the junction behind it. A hit can push a vehicle
// there without the junction being kept clear for it.
bool isInsideJunction(const Vehicle& vehicle, const RoadGraph& graph);

// Where its road moves over into another, without a gap for it. A hit can push a
// vehicle there.
bool isBetweenLanes(const Vehicle& vehicle, const RoadGraph& graph);

// False when the two are too far apart to matter to each other.
bool isWithinSightOf(const RoadPose& pose, const PlayerCar& body);
} // namespace blendiny::Traffic
