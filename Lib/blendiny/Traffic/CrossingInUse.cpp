// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "CrossingInUse.h"

#include "PlanBox.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace blendiny::Traffic
{
namespace
{
using Plan::Box;
using Plan::Vector;

// Twice the decelerations, in metres per second squared.
constexpr auto brakingBeforeCrossing = 7.0;
constexpr auto expectedBraking = 7.2;

constexpr auto stoppingMargin = 0.11;

// A vehicle that waits stands this far outside of what must be clear.
constexpr auto depthOfWaiting = 0.24;

constexpr auto sampleSpacing = 0.4;
constexpr auto numRefinements = 7;

Box boxOf(const CrossingInUse& crossing)
{
    return {crossing.centre, crossing.along, crossing.halfSpan, crossing.halfDepth};
}

Box partToKeepClear(const CrossingInUse& crossing)
{
    auto box = boxOf(crossing);
    box.halfWidth -= depthOfWaiting;
    return box;
}

Box boxOf(const RoadPose& pose, const VehicleSize& size)
{
    return {pose.position, pose.direction, size.length / 2.0, size.width / 2.0};
}

// How far the vehicle can follow its lane before it touches the box.
std::optional<double> metresBefore(const Box& box,
                                   const Vehicle& vehicle,
                                   const ActiveRoads& roads,
                                   double farthest)
{
    auto vehicleAt = [&](double metres)
    {
        return boxOf(roads.getGraph().poseAt(roads.advance(vehicle.place, metres)),
                     vehicle.size());
    };

    auto now = vehicleAt(0.0);
    auto reach = now.radius() + box.radius();

    if ((now.centre - box.centre).length() > reach + farthest)
        return {};

    if (doTouch(now, box))
        return 0.0;

    for (auto free = 0.0; free < farthest;)
    {
        auto distance = (vehicleAt(free).centre - box.centre).length();
        auto next =
            std::min(farthest, free + std::max(sampleSpacing, distance - reach));

        if (!doTouch(vehicleAt(next), box))
        {
            free = next;
            continue;
        }

        for (auto count = 0; count < numRefinements; ++count)
        {
            auto middle = (free + next) / 2.0;
            (doTouch(vehicleAt(middle), box) ? next : free) = middle;
        }

        return free;
    }

    return {};
}
} // namespace

void limitForCrossing(MotionPlan& plan,
                      const Vehicle& vehicle,
                      const ActiveRoads& roads,
                      const CrossingInUse& crossing)
{
    constexpr auto metresToSpare = 1.0;

    auto farthest =
        vehicle.speed * vehicle.speed / brakingBeforeCrossing + metresToSpare;
    auto room = metresBefore(boxOf(crossing), vehicle, roads, farthest);

    if (!room)
        return;

    auto isOnCrossing =
        *room == 0.0
        && metresBefore(partToKeepClear(crossing), vehicle, roads, 0.0).has_value();

    if (isOnCrossing)
        return;

    plan.limitRoom(*room);
    plan.limitSpeed(std::sqrt(brakingBeforeCrossing * *room));
}

bool canStopBefore(const Vehicle& vehicle,
                   const ActiveRoads& roads,
                   const CrossingInUse& crossing)
{
    auto metresToStop =
        vehicle.speed * vehicle.speed / expectedBraking + stoppingMargin;
    return !metresBefore(partToKeepClear(crossing), vehicle, roads, metresToStop);
}

bool canStopBefore(const PlayerCar& car, const CrossingInUse& crossing)
{
    constexpr auto reactionSeconds = 0.23;
    constexpr auto braking = 9.4;

    auto speed = Vector {car.velocity}.dot(car.forward);
    auto metres = speed * (reactionSeconds + std::abs(speed) / braking);

    auto swept = Box {Vector {car.position} + Vector {car.forward} * (metres / 2.0),
                      car.forward,
                      (car.length + std::abs(metres)) / 2.0,
                      car.width / 2.0};
    return !doTouch(swept, partToKeepClear(crossing));
}

PlayerCar obstacleOn(const CrossingInUse& crossing)
{
    return {.position = crossing.centre,
            .forward = crossing.along,
            .velocity = {},
            .length = 2.0 * crossing.halfSpan,
            .width = 2.0 * crossing.halfDepth};
}
} // namespace blendiny::Traffic
