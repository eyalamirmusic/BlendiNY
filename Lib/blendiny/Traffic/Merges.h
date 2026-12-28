#pragma once

#include "ActiveRoads.h"
#include "Fleet.h"
#include "MotionPlan.h"
#include "PlayerCar.h"
#include "Viewer.h"

#include <span>

namespace blendiny::Traffic
{
// Something near the road that is not where the fleet's vehicles are.
struct Bystander
{
    PlayerCar body;

    // Of the vehicle in the fleet whose body it is, or below zero.
    int number = -1;
};

// A viewer on foot.
Bystander personAt(const Viewer& viewer);

// Lets vehicles on a road that merges move over once there is a gap beside it. Until
// then they wait before the place where the road starts to move over.
//
// Views the roads and the terrain, which must outlive it.
class Merges
{
public:
    Merges(const ActiveRoads& roadsToUse, const World::Terrain& terrainToUse);

    // Call before the first plan of a step, once the fleet has its new positions.
    // Vehicles that may move over from now on count on both lanes at once.
    void beginStep(Fleet& fleet,
                   double stepSeconds,
                   std::span<const Bystander> bystanders = {});

    // Keeps a vehicle behind the place where it must wait, or opens a gap for one
    // that wants to move over before it.
    void plan(const Fleet& fleet, VehicleIndex index, MotionPlan& plan) const;

private:
    // The vehicle that has waited longest to move over into a road.
    struct Request
    {
        RoadIndex target = 0;
        VehicleIndex vehicle = 0;
    };

    void ask(Fleet& fleet,
             VehicleIndex index,
             double stepSeconds,
             std::span<const Bystander> bystanders);
    void add(const Fleet& fleet, Request request);

    bool hasGap(const Fleet& fleet, const Request& request) const;
    bool isBlocked(const Vehicle& vehicle, const Bystander& bystander) const;

    const ActiveRoads& roads;
    const RoadGraph& graph;
    const World::Terrain& terrain;
    eacp::Vector<Request> requests;
};

// Where a vehicle on a merging road is, from the start of the road beside it.
double distanceBeside(const RoadGraph& graph, const RoadPlace& place);

// Stops a vehicle that moves over short of a viewer on foot. It looks along the way,
// which bends away from the vehicle's direction.
void limitForWalkerWhileMerging(MotionPlan& plan,
                                const Vehicle& vehicle,
                                const ActiveRoads& roads,
                                const World::Terrain& terrain,
                                const Viewer& viewer);
} // namespace blendiny::Traffic
