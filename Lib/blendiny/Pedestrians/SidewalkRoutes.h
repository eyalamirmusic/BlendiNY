#pragma once

#include "PedestrianAppearance.h"
#include "SidewalkRoute.h"

#include <blendiny/Bridges/Bridge.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Tile.h>

#include <optional>

namespace blendiny::Pedestrians
{
// Into SidewalkRoutes::getRoutes().
using RouteIndex = int;

struct RouteWalker
{
    auto operator<=>(const RouteWalker&) const = default;

    RouteIndex route = 0;

    // Below the route's numWalkers().
    int walker = 0;
};

// Metres, seconds and radians.
struct WalkerPose
{
    World::PointXZ position;

    // As in PedestrianAppearance.
    double heading = 0.0;

    // From the route's start.
    double distance = 0.0;

    double pace = 0.0;

    // Since the clock was 0. Over the length of the body's stride, it gives the
    // walk cycles done.
    double metresWalked = 0.0;

    // As in PedestrianAppearance.
    double strideWeight = 1.0;
};

struct PosedWalker
{
    RouteWalker walker {};
    WalkerPose pose;
};

// Every route of the city that people walk along the sidewalks. They keep to their
// block and never cross a street. Safe to query from several threads at once.
class SidewalkRoutes
{
public:
    explicit SidewalkRoutes(const eacp::Vector<World::Tile>& tiles);

    // With loops round SoHo's blocks, which the tiles leave out. The footprints must
    // include SoHo's buildings, and are not kept.
    SidewalkRoutes(const eacp::Vector<World::Tile>& tiles,
                   const World::Soho& soho,
                   const Movement::Footprints& footprints);

    // As keepOffObstacles(). Call it before sharing the routes.
    void keepOff(const eacp::Vector<Bridges::Bridge>& bridges,
                 const eacp::Vector<World::Ring>& walls,
                 const Movement::CollisionWorld& world);

    // In the order of their ids.
    const eacp::Vector<SidewalkRoute>& getRoutes() const { return routes; }
    const SidewalkRoute& operator[](RouteIndex route) const { return routes[route]; }

    std::optional<RouteIndex> find(int id) const;

    WalkerIdentity identityOf(RouteWalker walker) const;

    // Nothing while the walker is in a hole of the route.
    std::optional<WalkerPose> poseAt(RouteWalker walker, double citySeconds) const;

    // Everyone within `radius` metres, whether or not their ticket lets them out.
    eacp::Vector<PosedWalker>
        walkersNear(World::PointXZ centre, double radius, double citySeconds) const;

    // Fully opaque. `height` is that of the ground at the walker's position.
    PedestrianAppearance appearanceOf(const PosedWalker& walker, float height) const;

private:
    eacp::Vector<SidewalkRoute> routes;
};
} // namespace blendiny::Pedestrians
