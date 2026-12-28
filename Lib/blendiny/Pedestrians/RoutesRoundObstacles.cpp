#include "RoutesRoundObstacles.h"

#include "RouteObstacles.h"
#include "WalkerMotion.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

constexpr auto spareAtObstacles = 0.03;
constexpr auto lineToWall =
    widestLane + Movement::CollisionWorld::wallClearance + spareAtObstacles;
constexpr auto lineToPost = widestLane + 0.246 + spareAtObstacles;
constexpr auto lineToKerb = widestLane + 0.2;

constexpr auto metresBetweenChecks = 0.25;

PlanVector pointOnLeg(const RouteLeg& leg, double distance)
{
    auto metres = (distance - leg.startDistance) * leg.stretch;
    return {leg.start.x + leg.direction.x * metres,
            leg.start.z + leg.direction.z * metres};
}

struct RouteStretch
{
    double length() const { return to - from; }

    // From the route's start.
    double from = 0.0;
    double to = 0.0;
};

// Calls `visit` with the leg and the distance, until it returns true.
template <typename Visit>
bool visitPlaces(const SidewalkRoute& route, RouteStretch stretch, Visit&& visit)
{
    for (auto& leg: route.legs)
    {
        auto from = std::max(leg.startDistance, stretch.from);
        auto to = std::min(leg.endDistance, stretch.to);

        if (from > to)
            continue;

        auto count = (int) std::ceil((to - from) / metresBetweenChecks);

        for (auto index = 0; index <= count; ++index)
            if (visit(leg, index == count ? to : from + index * metresBetweenChecks))
                return true;
    }

    return false;
}

std::optional<RouteStretch> firstBlockedStretch(const SidewalkRoute& route,
                                                const RouteObstacles& obstacles)
{
    auto blocked = std::optional<RouteStretch> {};

    visitPlaces(route,
                {0.0, route.length},
                [&](const RouteLeg& leg, double distance)
                {
                    if (!obstacles.isBlocked(pointOnLeg(leg, distance), lineToWall))
                        return blocked.has_value();

                    if (!blocked)
                        blocked = {distance, distance};

                    blocked->to = distance;
                    return false;
                });

    return blocked;
}

bool belongsOnBridge(const SidewalkRoute& route, const RouteObstacles& obstacles)
{
    constexpr auto metresAlongIt = 20.0;

    auto metres = 0.0;

    return visitPlaces(
        route,
        {0.0, route.length},
        [&](const RouteLeg& leg, double distance)
        {
            if (obstacles.isAlongDeck(pointOnLeg(leg, distance), leg.direction))
                metres += metresBetweenChecks;

            return metres > metresAlongIt;
        });
}

// A stretch of a route moved sideways: all the way where something is in the way, and
// gradually before and after it.
struct SideStep
{
    static constexpr auto rampPerMetre = 5.0;

    double rampLength() const { return std::abs(metres) * rampPerMetre; }
    RouteStretch reach() const
    {
        return {blocked.from - rampLength(), blocked.to + rampLength()};
    }

    PlanVector movedAt(PlanVector point, double distance) const
    {
        auto outside = std::max(blocked.from - distance, distance - blocked.to);
        auto share = std::clamp(1.0 - outside / rampLength(), 0.0, 1.0);
        auto eased = share * share * (3.0 - 2.0 * share);
        return {point.x + sideways.x * metres * eased,
                point.z + sideways.z * metres * eased};
    }

    RouteStretch blocked;
    PlanVector sideways;
    double metres = 0.0;
};

class SideStepFinder
{
public:
    SideStepFinder(const SidewalkRoute& routeToUse,
                   const RouteObstacles& obstaclesToUse,
                   const Movement::CollisionWorld& worldToUse)
        : route(routeToUse)
        , obstacles(obstaclesToUse)
        , world(worldToUse)
    {
    }

    // The shortest one, to either side.
    std::optional<SideStep> find(RouteStretch blocked) const
    {
        constexpr auto widest = 4.0;
        constexpr auto step = 0.05;

        for (auto metres = step; metres <= widest; metres += step)
            for (auto side: {1.0, -1.0})
            {
                auto sideStep =
                    SideStep {blocked, acrossRoute(blocked), side * metres};

                if (fits(sideStep))
                    return sideStep;
            }

        return {};
    }

private:
    // Of the leg halfway, so that all of the stretch moves the same way.
    PlanVector acrossRoute(RouteStretch blocked) const
    {
        auto middle = (blocked.from + blocked.to) * 0.5;
        auto across = PlanVector {};

        for (auto& leg: route.legs)
            if (leg.startDistance <= middle)
                across = {leg.direction.z, -leg.direction.x};

        return across;
    }

    bool fits(const SideStep& sideStep) const
    {
        auto [from, to] = sideStep.reach();

        if (route.isLoop && (from < 0.0 || to > route.length))
            return false;

        return !visitPlaces(route,
                            {from, to},
                            [&](const RouteLeg& leg, double distance)
                            { return !fitsAt(sideStep, leg, distance); });
    }

    bool fitsAt(const SideStep& sideStep, const RouteLeg& leg, double distance) const
    {
        auto line = pointOnLeg(leg, distance);
        auto moved = sideStep.movedAt(line, distance);

        return isSameGround(line, moved, sideStep.sideways)
               && !obstacles.isBlocked(moved, lineToWall)
               && !world.isNearBuilding(moved, lineToWall)
               && !world.getPosts().isWithin(moved, lineToPost);
    }

    bool isSameGround(PlanVector line, PlanVector moved, PlanVector sideways) const
    {
        auto& ground = world.getGround();
        auto expected = ground.levelAt(line.rounded());

        for (auto side: {-lineToKerb, 0.0, lineToKerb})
        {
            auto place = PlanVector {moved.x + sideways.x * side,
                                     moved.z + sideways.z * side};
            auto found = ground.levelAt(place.rounded());

            if (!expected || !found || found->surface != expected->surface)
                return false;
        }

        return true;
    }

    const SidewalkRoute& route;
    const RouteObstacles& obstacles;
    const Movement::CollisionWorld& world;
};

RouteLeg legBetween(PlanVector start, PlanVector end, RouteStretch distances)
{
    auto x = end.x - start.x;
    auto z = end.z - start.z;
    auto length = std::hypot(x, z);

    return {.startDistance = distances.from,
            .endDistance = distances.to,
            .start = start.rounded(),
            .direction = {(float) (x / length), (float) (z / length)},
            .stretch = length / distances.length()};
}

void addMovedLeg(SidewalkRoute& route, const RouteLeg& leg, const SideStep& sideStep)
{
    constexpr auto longestPiece = 0.4;
    constexpr auto shortestPiece = 0.001;

    auto reach = sideStep.reach();
    auto from = std::clamp(reach.from, leg.startDistance, leg.endDistance);
    auto to = std::clamp(reach.to, leg.startDistance, leg.endDistance);

    if (to - from < shortestPiece)
    {
        route.legs.add(leg);
        return;
    }

    if (from > leg.startDistance)
    {
        auto before = leg;
        before.endDistance = from;
        route.legs.add(before);
    }

    auto count = (int) std::ceil((to - from) / longestPiece);
    auto movedAt = [&](double distance)
    { return sideStep.movedAt(pointOnLeg(leg, distance), distance); };

    for (auto index = 0; index < count; ++index)
    {
        auto piece =
            RouteStretch {std::lerp(from, to, (double) index / count),
                          std::lerp(from, to, (double) (index + 1) / count)};
        auto start = movedAt(piece.from);
        auto end = movedAt(piece.to);
        route.legs.add(legBetween(start, end, piece));
        route.include(start.rounded());
        route.include(end.rounded());
    }

    if (to < leg.endDistance)
    {
        auto after = leg;
        after.startDistance = to;
        after.start = pointOnLeg(leg, to).rounded();
        route.legs.add(after);
    }
}

void apply(const SideStep& sideStep, SidewalkRoute& route)
{
    auto legs = std::exchange(route.legs, {});

    for (auto& leg: legs)
        addMovedLeg(route, leg, sideStep);
}

// False where there is no way.
bool goRound(SidewalkRoute& route,
             const RouteObstacles& obstacles,
             const Movement::CollisionWorld& world)
{
    constexpr auto mostSideSteps = 40;

    for (auto count = 0; count < mostSideSteps; ++count)
    {
        auto blocked = firstBlockedStretch(route, obstacles);

        if (!blocked)
            return true;

        auto sideStep = SideStepFinder {route, obstacles, world}.find(*blocked);

        if (!sideStep)
            return false;

        apply(*sideStep, route);
    }

    return false;
}
} // namespace

void keepOffObstacles(eacp::Vector<SidewalkRoute>& routes,
                      const eacp::Vector<Bridges::Bridge>& bridges,
                      const eacp::Vector<World::Ring>& walls,
                      const Movement::CollisionWorld& world)
{
    constexpr auto furthestSideways = 5.f;

    auto all = RouteObstacles {bridges, walls, world};

    auto removed = eacp::Vector<int> {};

    for (auto& route: routes)
    {
        auto obstacles = all.within({route.lowest, route.highest}, furthestSideways);

        if (!obstacles || !firstBlockedStretch(route, *obstacles))
            continue;

        if (belongsOnBridge(route, *obstacles) || !goRound(route, *obstacles, world))
            removed.add(route.id);
    }

    routes.eraseIf(
        [&](const SidewalkRoute& route)
        { return std::ranges::find(removed, route.id) != removed.end(); });
}
} // namespace blendiny::Pedestrians
