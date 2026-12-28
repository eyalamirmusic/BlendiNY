#pragma once

#include "ActiveRoads.h"
#include "Fleet.h"
#include "MotionPlan.h"

#include <map>
#include <utility>

namespace blendiny::Traffic
{
// Keeps vehicles at the stop line for a red light, for crossing traffic and for a
// full exit. Junctions too close together to wait between are entered as one.
//
// Views the roads, which must outlive it. New vehicles must appear before the stop
// line of their road: one that appears past it may meet others in the junction.
class Junctions
{
public:
    // A faster leader is expected to leave the junction in time.
    static constexpr auto slowLeaderSpeed = 2.6;

    // A front further over the line than this no longer stops for it, so nothing may
    // start there that has not taken the junction.
    static constexpr auto lineTolerance = 0.5;

    explicit Junctions(const ActiveRoads& roadsToUse);

    // Call before the first plan of a step, once the fleet has its new positions.
    void beginStep(Fleet& fleet, double citySeconds, double stepSeconds);

    // Limits the plan at the next stop line, or takes the junctions behind it. They
    // count as taken at once for the vehicles planned after it. The vehicle must
    // then keep to the plan's room, and add what it moves to its metresTravelled.
    void plan(Fleet& fleet,
              VehicleIndex index,
              const std::optional<Leader>& leader,
              MotionPlan& plan);

private:
    // A road that ends at a junction the vehicle has not taken yet.
    struct Approach
    {
        RoadIndex road = 0;

        // From the middle of the vehicle.
        double distanceToEnd = 0.0;

        // From the vehicle's front to the stop line.
        double clearance = 0.0;
    };

    // In driving order. Only before the first is there space to wait.
    using Crossing = eacp::Vector<Approach>;

    // A vehicle in the junction at the road's end, or one that waits to be let in.
    struct Occupant
    {
        VehicleIndex vehicle = 0;
        RoadIndex road = 0;

        // At the start of the step, so that two never wait for each other.
        double secondsGivingWay = 0.0;
    };

    void take(Vehicle& vehicle, VehicleIndex index, const Crossing& crossing);
    void addClaim(const Vehicle& vehicle, VehicleIndex index);

    // Until its rear leaves the junction.
    double metresToClear(const Vehicle& vehicle, const Approach& approach) const;

    Crossing nextCrossing(const Vehicle& vehicle) const;
    std::optional<Approach> nextApproach(const Vehicle& vehicle) const;

    bool canStopAt(const Vehicle& vehicle, const Approach& approach) const;
    bool isStoppedBySignal(const Vehicle& vehicle, const Crossing& crossing) const;
    bool meetsRedInside(const Vehicle& vehicle, const Crossing& crossing) const;
    bool wouldStandInCrossing(const Vehicle& vehicle,
                              const Crossing& crossing,
                              const std::optional<Leader>& leader) const;
    bool hasExit(const Fleet& fleet,
                 VehicleIndex index,
                 const Crossing& crossing) const;

    eacp::Vector<RoadIndex> entriesThrough(RoadIndex road, RoadIndex excluded) const;

    double spaceLeftForOthers(const Fleet& fleet,
                              VehicleIndex index,
                              RoadIndex entry) const;

    bool isOccupied(VehicleIndex index, const Crossing& crossing);
    bool mustGiveWay(const Fleet& fleet,
                     VehicleIndex index,
                     const Crossing& crossing);
    bool isInTheWay(const Occupant& occupant, const Crossing& crossing);
    bool canPassAbreast(RoadIndex a, RoadIndex b);

    const ActiveRoads& roads;
    const RoadGraph& graph;
    eacp::Vector<Occupant> holders;
    eacp::Vector<Occupant> claims;
    std::map<std::pair<RoadIndex, RoadIndex>, bool> abreastPairs;
    double now = 0.0;
    double step = 0.0;
};
} // namespace blendiny::Traffic
