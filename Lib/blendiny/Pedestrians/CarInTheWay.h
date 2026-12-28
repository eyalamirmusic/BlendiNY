#pragma once

#include "SidewalkRoutes.h"

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Traffic/PlayerCar.h>

#include <optional>

namespace blendiny::Pedestrians
{
// The player's car as people on foot see it: what they walk round, wait for and
// keep clear of. Metres and radians, with headings as in PedestrianAppearance.
class CarInTheWay
{
public:
    // Must not outlive the world.
    CarInTheWay(const Traffic::PlayerCar& carToUse,
                const Movement::CollisionWorld& worldToUse);

    World::PointXZ position() const { return car.position; }

    // Whether any part of it is off the road. Only then do people on the sidewalks
    // mind it.
    bool isOnSidewalk() const { return standsOnSidewalk; }

    bool isMoving() const { return speed >= slowestMoving; }

    // Too close to it for anyone to step there.
    bool isInTheWayAt(World::PointXZ point) const;

    // Whether the car reaches somebody there, or is about to.
    bool touches(World::PointXZ point) const;

    // Whether somebody who was touched there still has no room.
    bool leavesNoRoomAt(World::PointXZ point) const;

    // The metres that somebody can walk straight on before they must wait for it.
    // Nothing when it is not in their way.
    std::optional<double> metresAhead(World::PointXZ point, double heading) const;

    // The same for somebody who crosses the street, who also keeps clear of the
    // mirrors.
    std::optional<double> metresAheadOnCrossing(World::PointXZ point,
                                                double heading) const;

    // What must be walked round, from a walker who goes straight on.
    struct Outline
    {
        // Metres ahead, negative behind.
        double start = 0.0;
        double end = 0.0;

        // The sidesteps to the left that just clear its two sides, negative to the
        // right.
        double left = 0.0;
        double right = 0.0;
    };

    // Reaches ahead of a moving car. Nothing far from it.
    std::optional<Outline> outlineFrom(World::PointXZ point, double heading) const;

private:
    static constexpr auto slowestMoving = 0.39;

    struct Box
    {
        bool contains(Movement::PlanVector place, double spare) const;

        // Along the car, from its middle.
        double back = 0.0;
        double front = 0.0;

        double halfWidth = 0.0;
    };

    // Along the car and to its left, from its middle.
    Movement::PlanVector relative(World::PointXZ point) const;
    Movement::PlanVector relativeDirection(double heading) const;

    // With what the car covers in the next seconds, up to a number of metres.
    Box boxAfter(double seconds, double mostMetres) const;

    bool isLevelWith(World::PointXZ point) const;
    bool reachesOffRoad() const;

    static std::optional<double> metresTo(const Box& box,
                                          Movement::PlanVector place,
                                          Movement::PlanVector direction);

    Traffic::PlayerCar car;
    const Movement::CollisionWorld* world = nullptr;

    // Along the car, negative in reverse.
    double speedForward = 0.0;

    double speed = 0.0;
    bool standsOnSidewalk = false;
};
} // namespace blendiny::Pedestrians
