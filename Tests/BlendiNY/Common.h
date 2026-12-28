#pragma once

#include <LoadedCity.h>

#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

// Loaded once for all tests of a run, because it is slow.
inline const std::shared_ptr<const LoadedCity>& city()
{
    static const auto shared = LoadedCity::embedded();
    return shared;
}

// As the city's data has them.
inline const blendiny::Pedestrians::SidewalkRoutes& untouchedRoutes()
{
    static const auto routes = blendiny::Pedestrians::SidewalkRoutes {
        blendiny::World::TileArchive::embedded().loadAll(),
        blendiny::World::Soho::embedded(),
        city()->getWorld().getFootprints()};
    return routes;
}

using RouteIds = eacp::Vector<int>;

inline std::string listed(const RouteIds& ids)
{
    auto text = std::string {};

    for (auto id: ids)
        text += " " + std::to_string(id);

    return text;
}

inline bool isSameRoute(const blendiny::Pedestrians::SidewalkRoute& a,
                        const blendiny::Pedestrians::SidewalkRoute& b)
{
    using blendiny::Pedestrians::RouteLeg;

    auto isSameLeg = [](const RouteLeg& x, const RouteLeg& y)
    {
        return x.startDistance == y.startDistance && x.endDistance == y.endDistance
               && x.start == y.start && x.direction == y.direction
               && x.stretch == y.stretch;
    };

    return a.id == b.id && a.length == b.length && a.isLoop == b.isLoop
           && a.isOneWay == b.isOneWay && a.seed == b.seed
           && a.walkersPerStream == b.walkersPerStream && a.gap == b.gap
           && a.speeds == b.speeds && a.lowest == b.lowest && a.highest == b.highest
           && std::ranges::equal(a.legs, b.legs, isSameLeg);
}

struct RouteChanges
{
    RouteIds removed;
    RouteIds bent;
};

inline RouteChanges
    changesBetween(const blendiny::Pedestrians::SidewalkRoutes& before,
                   const blendiny::Pedestrians::SidewalkRoutes& after)
{
    auto changes = RouteChanges {};

    for (auto& route: before.getRoutes())
    {
        auto index = after.find(route.id);

        if (!index)
            changes.removed.add(route.id);
        else if (!isSameRoute(route, after[*index]))
            changes.bent.add(route.id);
    }

    return changes;
}

inline void
    checkGoesRoundSmoothly(const blendiny::Pedestrians::SidewalkRoute& route,
                           const blendiny::Pedestrians::SidewalkRoute& before)
{
    constexpr auto mostStretch = 1.07;

    nano::check(route.length == before.length);
    nano::check(route.seed == before.seed);
    nano::check(route.numWalkers() == before.numWalkers());
    nano::check(route.legs.back().endDistance == before.legs.back().endDistance);

    for (auto index = 0; index < route.legs.size(); ++index)
    {
        auto& leg = route.legs[index];
        nano::check(leg.stretch < mostStretch);

        if (index == 0)
            continue;

        auto& last = route.legs[index - 1];
        auto metres = (last.endDistance - last.startDistance) * last.stretch;
        auto x = last.start.x + last.direction.x * metres - leg.start.x;
        auto z = last.start.z + last.direction.z * metres - leg.start.z;
        nano::check(last.endDistance == leg.startDistance);
        nano::check(std::hypot(x, z) < 0.1);
    }
}

// Whether `isInTheWay` is true of anywhere that anyone is within one round of the
// route.
template <typename IsInTheWay>
bool walksThrough(const blendiny::Pedestrians::SidewalkRoutes& routes,
                  blendiny::Pedestrians::RouteIndex route,
                  IsInTheWay&& isInTheWay)
{
    constexpr auto secondsOfStep = 0.4;

    for (auto walker = 0; walker < routes[route].numWalkers(); ++walker)
    {
        auto pace = routes[route].speeds[routes.identityOf({route, walker}).stream];
        auto seconds = routes[route].streamLength() / pace;

        for (auto time = 0.0; time < seconds; time += secondsOfStep)
            if (auto pose = routes.poseAt({route, walker}, time))
                if (isInTheWay(pose->position))
                    return true;
    }

    return false;
}
