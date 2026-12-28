#pragma once

#include "CrossingsCommon.h"

#include <blendiny/Pedestrians/CrossingWalkers.h>
#include <blendiny/Pedestrians/StepsAside.h>

#include <limits>
#include <optional>

namespace PedestriansTests
{
struct WalkerAtCrossing
{
    const blendiny::Pedestrians::Crossing& crossing;
    const blendiny::Pedestrians::CrossingPath& path;
    const blendiny::Pedestrians::CrossingLane& lane;
    const blendiny::Pedestrians::CrossingWalker& walker;
};

template <typename Visitor>
void forEveryCrossingWalker(const blendiny::Pedestrians::CrossingWalkers& people,
                            Visitor&& visit)
{
    for (auto& active: people.getActiveCrossings())
    {
        auto& crossing = cityCrossings()[active.crossing];

        for (auto index = 0; index < active.lanes.size(); ++index)
            for (auto& walker: active.lanes[index].walkers)
                visit(WalkerAtCrossing {
                    crossing, crossing.paths[index], active.lanes[index], walker});
    }
}

inline double metresApart(const blendiny::Pedestrians::CrossingWalker& a,
                          const blendiny::Pedestrians::CrossingWalker& b)
{
    return std::hypot(a.now.position.x - b.now.position.x,
                      a.now.position.z - b.now.position.z);
}

// Plays the people at the city's crosswalks one step at a time and looks for mistakes.
struct CrossingWatch
{
    using PointXZ = blendiny::World::PointXZ;
    using Walkers = blendiny::Pedestrians::CrossingWalkers;

    static constexpr auto stepSeconds = Walkers::stepSeconds;

    void run(PointXZ viewer, double seconds)
    {
        auto steps = (int) std::lround(seconds / stepSeconds);

        for (auto index = 0; index < steps; ++index)
            step(viewer);
    }

    void step(PointXZ viewer, const blendiny::Traffic::Traffic* traffic = nullptr)
    {
        // In the middle of a step, so that rounding does not matter.
        ++numSteps;
        people.update(viewer, (numSteps + 0.5) * stepSeconds, traffic);
        most = std::max(most, people.walkerCount());
        forEveryCrossingWalker(people,
                               [&](const WalkerAtCrossing& each) { note(each); });
    }

    double secondsSinceGreen(const blendiny::Pedestrians::Crossing& crossing) const
    {
        using namespace blendiny::Traffic;

        auto greenStart = crossing.axis == StreetAxis::Uptown ? 44.0 : 0.0;
        return std::fmod(numSteps * stepSeconds - greenStart + signalCycleSeconds,
                         signalCycleSeconds);
    }

    void note(const WalkerAtCrossing& each)
    {
        constexpr auto secondsToSetOff = 28.0;
        constexpr auto secondsToFinish = 42.0;
        constexpr auto rounding = 1e-6;

        auto& [crossing, path, lane, walker] = each;
        auto distance = walker.now.distance;
        auto seconds = secondsSinceGreen(crossing);
        auto isOnRoad = distance > path.nearKerb && distance < path.farKerb;

        if (walker.before.distance <= path.waitingPoint
            && distance > path.waitingPoint)
        {
            ++numSetOff;
            numSetOffLate += seconds > secondsToSetOff + rounding;
        }

        if (isOnRoad)
        {
            numCaughtOnRoad += seconds > secondsToFinish + rounding;
            latestOnRoad = std::max(latestOnRoad, seconds);
        }

        numAppearedOnRoad +=
            walker.age <= stepSeconds && walker.before.distance > path.waitingPoint;

        auto turn = angleBetween(walker.now.heading, walker.before.heading);
        largestStep = std::max(largestStep, distance - walker.before.distance);
        largestTurn = std::max(largestTurn, turn);
        numBackwards += distance < walker.before.distance;

        for (auto& other: lane.walkers)
            if (&other != &walker)
                nearestInLane = std::min(nearestInLane, metresApart(walker, other));
    }

    Walkers people {cityCrossings(), sohoWorld().getTerrain()};
    int numSteps = 0;

    int most = 0;
    int numSetOff = 0;
    int numSetOffLate = 0;
    int numCaughtOnRoad = 0;
    int numAppearedOnRoad = 0;
    int numBackwards = 0;
    double latestOnRoad = 0.0;
    double nearestInLane = std::numeric_limits<double>::infinity();
    double largestStep = 0.0;
    double largestTurn = 0.0;
};

// Pairs of a walker on a route and one at a crossing, in every step.
struct Meetings
{
    int numTouching = 0;
    int numTouchingWaiting = 0;

    // If nobody stepped aside.
    int numTouchingOnLines = 0;
    int numTouchingWaitingOnLines = 0;

    // Walkers who stepped from their line's sidewalk onto something else.
    int numOffSidewalk = 0;
};

inline std::optional<int> surfaceUnder(blendiny::World::PointXZ point)
{
    auto ground = worldWithPosts().getGround().levelAt(point);
    return ground ? std::optional {ground->surface} : std::nullopt;
}

inline Meetings watchMeetings(blendiny::World::PointXZ viewer, double seconds)
{
    using namespace blendiny::Pedestrians;

    constexpr auto touching = 0.43;
    constexpr auto radius = 40.0;

    auto found = Meetings {};
    auto watch = CrossingWatch {};
    auto stepsAside = StepsAside {sohoRoutes(), worldWithPosts()};
    auto steps = (int) std::lround(seconds / CrossingWatch::stepSeconds);

    for (auto index = 0; index < steps; ++index)
    {
        watch.step(viewer);

        // When the walkers at the crossings are where their last step ends.
        auto now = (watch.numSteps + 1) * CrossingWatch::stepSeconds;
        stepsAside.update({viewer}, now - 1e-6, &watch.people);

        for (auto& onLine: sohoRoutes().walkersNear(viewer, radius, now))
        {
            auto walker = stepsAside.apply(onLine);
            found.numOffSidewalk += walker.pose.position != onLine.pose.position
                                    && surfaceUnder(walker.pose.position)
                                           != surfaceUnder(onLine.pose.position);

            watch.people.forEachWalker(
                [&](const CrossingWalker& other, const CrossingPath& path)
                {
                    auto place = other.now.position.rounded();
                    auto isWaiting = other.now.speed == 0.0
                                     && other.now.distance <= path.waitingPoint;
                    auto touches =
                        distanceBetween(walker.pose.position, place) < touching;
                    auto touchesOnLine =
                        distanceBetween(onLine.pose.position, place) < touching;

                    found.numTouching += touches;
                    found.numTouchingWaiting += touches && isWaiting;
                    found.numTouchingOnLines += touchesOnLine;
                    found.numTouchingWaitingOnLines += touchesOnLine && isWaiting;
                });
        }
    }

    return found;
}
} // namespace PedestriansTests
