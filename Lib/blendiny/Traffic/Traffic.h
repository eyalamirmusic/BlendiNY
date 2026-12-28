#pragma once

#include "CrossingInUse.h"
#include "Dispatch.h"
#include "DisplacedVehicle.h"
#include "Junctions.h"
#include "Merges.h"
#include "PlayerCar.h"
#include "VehicleAppearance.h"

namespace blendiny::Traffic
{
// The moving traffic around the viewer. The same calls always give the same
// vehicles. Use it from one thread.
class Traffic
{
public:
    static constexpr auto stepSeconds = 1.0 / 30.0;

    // After a longer stall the traffic goes on from where it was.
    static constexpr auto maxSecondsPerUpdate = 0.25;

    // Views both, which must outlive it. Has no vehicles until the first update.
    Traffic(const RoadGraph& graph,
            const World::Terrain& terrainToUse,
            double reach = Dispatch::standardReach);

    Traffic(const Traffic&) = delete;
    Traffic& operator=(const Traffic&) = delete;

    // Call once per frame, with the time that the city's signals show and the
    // seconds since the last call. The viewer may jump. Vehicles stop for the
    // player's car, driven or parked, but nothing keeps it from hitting them.
    void update(const Viewer& viewer,
                double citySeconds,
                double seconds,
                const std::optional<PlayerCar>& playerCar = {});

    // Takes a vehicle off its lane, or moves one that is off it already. From now on
    // only this moves it. Vehicles are known by their numbers.
    void displace(int number, const PlayerCar& body);

    // Lets a displaced vehicle drive on from the nearest point of its lane. False,
    // and it stays displaced, inside a junction, too close to the start of a road or
    // between two lanes without a gap for it.
    bool rejoin(int number);

    void setSpeed(int number, double metresPerSecond);

    // Takes a vehicle out of the traffic, in the next update that takes a step.
    void remove(int number) { leaving.add(number); }

    // Cars that are not part of the traffic but may lie in its way. From the next
    // update on every vehicle stops for them, also a displaced one.
    void setObstacles(eacp::Vector<PlayerCar> newObstacles);

    // From the next update on vehicles stop before these, and none appears on them.
    // Only one that isClear() is sure to stay so.
    void setCrossingsInUse(eacp::Vector<CrossingInUse> newCrossings);

    // Whether no car is on the crossing or too close to stop before it, the player's
    // car and the obstacles included.
    bool isClear(const CrossingInUse& crossing) const;

    // Null for one that is on its lane or gone. Valid until the next call that
    // changes the traffic.
    const DisplacedVehicle* findDisplaced(int number) const;

    // Of every vehicle, at the time of the last update. Valid until the next.
    const eacp::Vector<VehicleAppearance>& getAppearances() const
    {
        return appearances;
    }

    // Up to one step ahead of the appearances, and in the same order.
    const Fleet& getFleet() const { return fleet; }
    const ActiveRoads& getActiveRoads() const { return dispatch.getActiveRoads(); }

private:
    // The last step of one vehicle.
    struct Move
    {
        RoadPlace start;
        double metres = 0.0;
    };

    void step(const Viewer& viewer,
              const std::optional<PlayerCar>& playerCar,
              double citySeconds);
    MotionPlan planFor(VehicleIndex index,
                       const Viewer& viewer,
                       const std::optional<PlayerCar>& playerCar);
    MotionPlan planForWalker(const Vehicle& vehicle, const Viewer& viewer) const;
    void advance(VehicleIndex index);
    void collectPlacesToKeepFree();
    eacp::Vector<Bystander>
        bystandersOf(const Viewer& viewer,
                     const std::optional<PlayerCar>& playerCar) const;

    std::optional<VehicleIndex> indexOf(int number) const;
    DisplacedVehicle* displacedWith(int number);
    void forgetVanished();

    void updateAppearances(double citySeconds);
    VehicleAppearance appearanceAt(VehicleIndex index, double citySeconds) const;

    const World::Terrain& terrain;
    Fleet fleet;
    Dispatch dispatch;
    Junctions junctions;
    Merges merges;

    // By vehicle.
    eacp::Vector<MotionPlan> plans;
    eacp::Vector<Move> moves;
    eacp::Vector<VehicleAppearance> appearances;

    eacp::Vector<DisplacedVehicle> displaced;
    eacp::Vector<PlayerCar> obstacles;
    eacp::Vector<CrossingInUse> crossingsInUse;

    // The obstacles and the crossings in use.
    eacp::Vector<PlayerCar> placesToKeepFree;

    // As of the last update.
    std::optional<PlayerCar> lastPlayerCar;

    // The numbers of vehicles.
    eacp::Vector<int> leaving;

    // So that the first update takes a step.
    double secondsToStep = stepSeconds;
};
} // namespace blendiny::Traffic
