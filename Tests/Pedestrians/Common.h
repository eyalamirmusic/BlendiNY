#pragma once

#include <blendiny/Pedestrians/SidewalkRoutes.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace PedestriansTests
{
inline bool isNear(double value, double expected, double tolerance)
{
    return std::abs(value - expected) <= tolerance;
}

inline double distanceBetween(blendiny::World::PointXZ a, blendiny::World::PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

// Of two headings, the shorter way round.
inline double angleBetween(double a, double b)
{
    return std::abs(std::remainder(a - b, 2.0 * std::numbers::pi));
}

inline const eacp::Vector<blendiny::World::Tile>& cityTiles()
{
    static const auto tiles = blendiny::World::TileArchive::embedded().loadAll();
    return tiles;
}

inline const blendiny::Pedestrians::SidewalkRoutes& cityRoutes()
{
    static const auto routes = blendiny::Pedestrians::SidewalkRoutes {cityTiles()};
    return routes;
}

inline blendiny::World::PointXZ endOf(const blendiny::Pedestrians::RouteLeg& leg)
{
    auto length = (leg.endDistance - leg.startDistance) * leg.stretch;
    return {(float) (leg.start.x + leg.direction.x * length),
            (float) (leg.start.z + leg.direction.z * length)};
}

// Where one leg does not start at the point where the leg before it ends.
struct Seam
{
    int route = 0;

    // Along the route.
    double distance = 0.0;

    double metresApart = 0.0;
    blendiny::World::PointXZ position;
};

inline eacp::Vector<Seam>
    seamsWiderThan(const blendiny::Pedestrians::SidewalkRoute& route, double metres)
{
    auto seams = eacp::Vector<Seam> {};

    auto addIfWide = [&](auto& before, auto& after)
    {
        auto apart = distanceBetween(endOf(before), after.start);

        if (apart > metres)
            seams.add({route.id, before.endDistance, apart, after.start});
    };

    for (auto index = 1; index < route.legs.size(); ++index)
    {
        auto& before = route.legs[index - 1];
        auto& after = route.legs[index];

        if (before.endDistance == after.startDistance)
            addIfWide(before, after);
    }

    if (route.isLoop && route.legs.back().endDistance == route.length
        && route.legs.front().startDistance == 0.0)
        addIfWide(route.legs.back(), route.legs.front());

    return seams;
}

struct Step
{
    double start = 0.0;
    double end = 0.0;

    // Metres moved plus radians turned.
    double change = 0.0;
};

inline Step stepBetween(const blendiny::Pedestrians::SidewalkRoutes& routes,
                        blendiny::Pedestrians::RouteWalker walker,
                        double start,
                        double end)
{
    auto before = routes.poseAt(walker, start);
    auto after = routes.poseAt(walker, end);

    if (!before || !after)
        return {start, end};

    return {start,
            end,
            distanceBetween(before->position, after->position)
                + angleBetween(before->heading, after->heading)};
}

constexpr auto turnStepSeconds = 0.02;

// While the walker of an open route turns round at its end, and then at its start.
inline Step largestStepAtTurns(const blendiny::Pedestrians::SidewalkRoutes& routes,
                               blendiny::Pedestrians::RouteWalker walker)
{
    constexpr auto secondsAround = 1.2;
    constexpr auto numSteps = (int) (2.0 * secondsAround / turnStepSeconds);

    auto& route = routes[walker.route];
    auto phase = routes.identityOf(walker).phase;
    auto largest = Step {};

    for (auto metres: {route.length, 2.0 * route.length})
    {
        auto first = (metres - phase) / route.speeds[0] - secondsAround;

        for (auto index = 0; index < numSteps; ++index)
        {
            auto start = first + index * turnStepSeconds;
            auto step = stepBetween(routes, walker, start, start + turnStepSeconds);

            if (step.change > largest.change)
                largest = step;
        }
    }

    return largest;
}

// What is left of the step's change within a moment too short for any real motion.
inline double jumpWithin(const blendiny::Pedestrians::SidewalkRoutes& routes,
                         blendiny::Pedestrians::RouteWalker walker,
                         Step step)
{
    for (auto halving = 0; halving < 10; ++halving)
    {
        auto middle = (step.start + step.end) * 0.5;
        auto firstHalf = stepBetween(routes, walker, step.start, middle);
        auto secondHalf = stepBetween(routes, walker, middle, step.end);
        step = firstHalf.change > secondHalf.change ? firstHalf : secondHalf;
    }

    return step.change;
}
} // namespace PedestriansTests
