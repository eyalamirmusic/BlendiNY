#include "Common.h"

#include <blendiny/Bridges/Bridges.h>
#include <blendiny/Landmarks/Landmarks.h>

#include <eacp/Core/Utils/Logging.h>

#include <chrono>
#include <limits>

namespace WalkersAtLandmarksTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using Landmarks::Landmark;
using Pedestrians::SidewalkRoute;
using Pedestrians::SidewalkRoutes;
using World::PointXZ;

constexpr auto bodyRadius = 0.2f;

struct Wall
{
    bool touches(PointXZ body) const
    {
        if (!bounds.contains(body, bodyRadius))
            return false;

        for (auto x: {-bodyRadius, 0.f, bodyRadius})
            for (auto z: {-bodyRadius, 0.f, bodyRadius})
                if (Movement::isInside(ring, {body.x + x, body.z + z}))
                    return true;

        return false;
    }

    bool isNear(const SidewalkRoute& route) const
    {
        constexpr auto margin = 5.f;

        return route.lowest.x < bounds.highest.x + margin
               && route.lowest.z < bounds.highest.z + margin
               && route.highest.x > bounds.lowest.x - margin
               && route.highest.z > bounds.lowest.z - margin;
    }

    World::Ring ring;
    Movement::PlanBounds bounds;
};

eacp::Vector<Wall> wallsOf(const Landmark& landmark)
{
    auto walls = eacp::Vector<Wall> {};

    for (auto& local: landmark.streetWalls)
    {
        auto& wall = walls.create();

        for (auto point: local)
            wall.ring.add(landmark.frame.toWorld(point));

        wall.bounds = Movement::PlanBounds::of(wall.ring);
    }

    return walls;
}

RouteIds routesThrough(const SidewalkRoutes& routes, const eacp::Vector<Wall>& walls)
{
    auto touchesAny = [&](PointXZ point)
    {
        return std::ranges::any_of(
            walls, [&](const Wall& wall) { return wall.touches(point); });
    };

    auto found = RouteIds {};

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        auto isNearAny = std::ranges::any_of(
            walls, [&](const Wall& wall) { return wall.isNear(routes[index]); });

        if (isNearAny && walksThrough(routes, index, touchesAny))
            found.add(routes[index].id);
    }

    return found;
}

// Without the landmarks' walls.
const SidewalkRoutes& roundBridgesOnly()
{
    static const auto shared = []
    {
        auto& world = city()->getWorld();
        auto routes = untouchedRoutes();
        routes.keepOff(Bridges::allBridges(world.getTerrain()), {}, world);
        return routes;
    }();
    return shared;
}

auto tNobody = test("WalkersAtLandmarks/nobodyWalksThroughAStreetWall") = []
{
    auto numWithWalls = 0;

    for (auto& landmark: Landmarks::allLandmarks())
    {
        auto walls = wallsOf(landmark);

        if (walls.empty())
            continue;

        ++numWithWalls;
        auto before = routesThrough(untouchedRoutes(), walls);
        auto after = routesThrough(city()->getSidewalks(), walls);

        LOG("Routes through ",
            landmark.name,
            " in the data:",
            listed(before),
            ", in the city:",
            listed(after));
        check(after.empty());
    }

    check(numWithWalls > 10);
};

// Its shops cover the route's whole sidewalk and most of the road beside it.
auto tShops =
    test("WalkersAtLandmarks/route2413ThroughGrandCentralsShopsIsClosed") = []
{
    constexpr auto grandCentralBin = 1035381;
    constexpr auto shopsRoute = 2413;

    auto walls = wallsOf(*Landmarks::findLandmark(grandCentralBin));
    check(routesThrough(untouchedRoutes(), walls) == RouteIds {shopsRoute});
    check(!city()->getSidewalks().find(shopsRoute));
};

auto tOthers = test("WalkersAtLandmarks/onlyRoutesInTheWayChange") = []
{
    auto [removed, bent] =
        changesBetween(roundBridgesOnly(), city()->getSidewalks());
    LOG("Removed at landmarks:", listed(removed), ", bent:", listed(bent));

    check(removed == RouteIds {2413});
    check(bent.empty());
};

// On a long straight sidewalk in Midtown, with room beside it.
struct NewWall
{
    static constexpr auto route = 14938;
    static constexpr auto middle = PointXZ {-694.65f, -3915.98f};

    explicit NewWall(float halfWidth)
        : ring {{middle.x - halfWidth, middle.z - halfWidth},
                {middle.x + halfWidth, middle.z - halfWidth},
                {middle.x + halfWidth, middle.z + halfWidth},
                {middle.x - halfWidth, middle.z + halfWidth}}
        , walls {Wall {ring, Movement::PlanBounds::of(ring)}}
    {
        routes.keepOff({}, {ring}, city()->getWorld());
    }

    World::Ring ring;
    eacp::Vector<Wall> walls;
    SidewalkRoutes routes = untouchedRoutes();
};

auto tNarrow = test("WalkersAtLandmarks/aNarrowWallIsGoneRound") = []
{
    auto wall = NewWall {0.3f};
    auto& before = untouchedRoutes();
    check(routesThrough(before, wall.walls) == RouteIds {NewWall::route});
    check(routesThrough(wall.routes, wall.walls).empty());

    auto [removed, bent] = changesBetween(before, wall.routes);
    check(removed.empty());
    check(bent == RouteIds {NewWall::route});
    checkGoesRoundSmoothly(wall.routes[*wall.routes.find(NewWall::route)],
                           before[*before.find(NewWall::route)]);
};

auto tWide = test("WalkersAtLandmarks/aWallAcrossTheSidewalkClosesIt") = []
{
    auto wall = NewWall {6.f};
    check(!wall.routes.find(NewWall::route));
    check(routesThrough(wall.routes, wall.walls).empty());
};

auto tTime = test("WalkersAtLandmarks/areFoundQuickly") = []
{
    constexpr auto numRuns = 7;

    auto& world = city()->getWorld();
    auto bridges = Bridges::allBridges(world.getTerrain());

    auto quickestWith = [&](bool hasWalls)
    {
        auto quickest = std::numeric_limits<double>::max();

        for (auto run = 0; run < numRuns; ++run)
        {
            auto routes = untouchedRoutes();
            auto start = std::chrono::steady_clock::now();
            auto walls = hasWalls ? Landmarks::allStreetWalls()
                                  : eacp::Vector<World::Ring> {};
            routes.keepOff(bridges, walls, world);
            auto time = std::chrono::steady_clock::now() - start;
            quickest = std::min(
                quickest, std::chrono::duration<double, std::milli>(time).count());
        }

        return quickest;
    };

    auto extra = quickestWith(true) - quickestWith(false);
    LOG("Keeping people off the landmarks takes ", extra, " ms more");
    check(extra < 100.0);
};
} // namespace WalkersAtLandmarksTests
