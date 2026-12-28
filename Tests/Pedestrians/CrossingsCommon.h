#pragma once

#include "SohoCommon.h"

#include <blendiny/City/SolidPosts.h>
#include <blendiny/Pedestrians/Crossings.h>
#include <blendiny/Pedestrians/WalkSignal.h>
#include <blendiny/Traffic/RoadGraph.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/SohoMarkings.h>
#include <blendiny/World/SohoSignals.h>

namespace PedestriansTests
{
// The archive's, with the signals and markings that the app adds for SoHo.
inline const eacp::Vector<blendiny::World::Tile>& tilesWithSoho()
{
    static const auto tiles = []
    {
        auto all = cityTiles();
        auto markings =
            blendiny::World::SohoMarkings {blendiny::World::Soho::embedded()};
        blendiny::World::addSohoSignals(all);

        for (auto& tile: all)
            markings.addTo(tile);

        return all;
    }();
    return tiles;
}

inline const blendiny::Movement::CollisionWorld& worldWithPosts()
{
    static const auto world = []
    {
        auto withPosts = sohoWorld();
        withPosts.setPosts(blendiny::City::solidPostsOf(tilesWithSoho()));
        return withPosts;
    }();
    return world;
}

inline const blendiny::Pedestrians::Crossings& cityCrossings()
{
    static const auto crossings =
        blendiny::Pedestrians::Crossings {tilesWithSoho(),
                                          worldWithPosts(),
                                          sohoRoutes(),
                                          blendiny::World::Soho::embedded()};
    return crossings;
}

inline const blendiny::Traffic::RoadGraph& cityRoads()
{
    static const auto roads = blendiny::Traffic::RoadGraph {
        blendiny::World::laneTilesWithSoho(cityTiles())};
    return roads;
}

inline double dotOf(blendiny::World::PointXZ a, blendiny::Movement::PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

// Whether cars that keep to the lane drive over the stripes, across their length.
inline bool drivesOver(const blendiny::Traffic::Leg& leg,
                       const blendiny::Pedestrians::Crossing& crossing)
{
    constexpr auto mostParallel = 0.5;

    auto& along = crossing.along;
    auto across = blendiny::Movement::PlanVector {along.z, -along.x};
    auto speedAcross = dotOf(leg.direction, across);

    if (std::abs(dotOf(leg.direction, along)) > mostParallel)
        return false;

    auto x = crossing.centre.x - leg.start.x;
    auto z = crossing.centre.z - leg.start.z;
    auto metres = (x * across.x + z * across.z) / speedAcross;
    auto place = metres * dotOf(leg.direction, along) - (x * along.x + z * along.z);

    return metres >= 0.0 && metres <= leg.length && place > crossing.roadStart
           && place < crossing.roadEnd;
}

// A lane that turns into the crosswalk's street keeps the signal of its own.
inline bool hasTurnedBefore(const blendiny::Traffic::Road& road,
                            const blendiny::Traffic::Leg& leg)
{
    constexpr auto straightest = 0.9;
    auto start = road.legs.front().direction;
    return dotOf(leg.direction, {start.x, start.z}) < straightest;
}

// Those with a signal that come straight at it.
inline eacp::Vector<blendiny::Traffic::RoadIndex>
    roadsOver(const blendiny::Pedestrians::Crossing& crossing)
{
    auto found = eacp::Vector<blendiny::Traffic::RoadIndex> {};

    for (auto index = 0; index < cityRoads().getRoads().size(); ++index)
    {
        auto& road = cityRoads()[index];

        if (road.hasSignal
            && std::ranges::any_of(road.legs,
                                   [&](const blendiny::Traffic::Leg& leg)
                                   {
                                       return drivesOver(leg, crossing)
                                              && !hasTurnedBefore(road, leg);
                                   }))
            found.add(index);
    }

    return found;
}
} // namespace PedestriansTests
