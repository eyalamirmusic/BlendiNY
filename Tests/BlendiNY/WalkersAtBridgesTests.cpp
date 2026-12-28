#include "Common.h"

#include <CityPeople.h>

#include <blendiny/Bridges/Bridges.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

using namespace nano;

namespace WalkersAtBridgesTests
{
using namespace blendiny;
using Bridges::Bridge;
using eacp::LOG;
using Pedestrians::SidewalkRoute;
using Pedestrians::SidewalkRoutes;
using World::PointXZ;

using Ids = eacp::Vector<int>;

constexpr auto bodyRadius = 0.2f;
constexpr auto personHeight = 2.f;

const eacp::Vector<Bridge>& bridges()
{
    static const auto all = Bridges::allBridges(city()->getWorld().getTerrain());
    return all;
}

// As the city's data has them.
const SidewalkRoutes& untouched()
{
    static const auto routes =
        SidewalkRoutes {World::TileArchive::embedded().loadAll(),
                        World::Soho::embedded(),
                        city()->getWorld().getFootprints()};
    return routes;
}

struct PlaceOnBridge
{
    float station = 0.f;
    float offset = 0.f;
};

PlaceOnBridge placeOn(const Bridge& bridge, PointXZ point)
{
    auto [centre, turn] = bridge.frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;

    return {bridge.middle - (x * std::sin(turn) + z * std::cos(turn)),
            x * std::cos(turn) - z * std::sin(turn)};
}

bool isInSupport(const Bridge& bridge, PlaceOnBridge place)
{
    return std::ranges::any_of(
        bridge.footprints,
        [&](const Bridges::Footprint& footprint)
        {
            auto along = std::abs(place.station - footprint.station);
            auto across = std::abs(place.offset - footprint.offset);
            return along < footprint.length * 0.5f + bodyRadius
                   && across < footprint.width * 0.5f + bodyRadius;
        });
}

bool isInLowDeck(const Bridge& bridge, PlaceOnBridge place, PointXZ point)
{
    auto z = bridge.middle - place.station;
    auto floor = std::numeric_limits<float>::quiet_NaN();

    for (auto& piece: bridge.pieces)
        for (auto& solid: piece.solids)
        {
            auto* deck = std::get_if<Landmarks::Deck>(&solid.shape);

            if (deck == nullptr)
                continue;

            for (auto index = 1; index < deck->path.size(); ++index)
            {
                auto& from = deck->path[index - 1];
                auto& to = deck->path[index];
                auto share = (z - from.at.z) / (to.at.z - from.at.z);

                if (!(share >= 0.f && share <= 1.f))
                    continue;

                auto offset = place.offset - std::lerp(from.at.x, to.at.x, share);

                if (offset < std::lerp(from.left, to.left, share)
                    || offset > std::lerp(from.right, to.right, share))
                    continue;

                if (std::isnan(floor))
                    floor = city()->getWorld().floorHeight(point);

                auto top = std::lerp(from.at.y, to.at.y, share);

                if (top > floor + 0.05f && top - deck->depth < floor + personHeight)
                    return true;
            }
        }

    return false;
}

bool isInBridge(PointXZ point, const eacp::Vector<Bridge>& all)
{
    return std::ranges::any_of(
        all,
        [&](const Bridge& bridge)
        {
            constexpr auto beyondRoad = 50.f;
            auto place = placeOn(bridge, point);

            return std::abs(place.offset) < bridge.halfWidth * 2.f
                   && place.station > bridge.road.start() - beyondRoad
                   && place.station < bridge.road.end() + beyondRoad
                   && (isInSupport(bridge, place)
                       || isInLowDeck(bridge, place, point));
        });
}

// Whether anyone does within one round of the route.
bool walksThrough(const SidewalkRoutes& routes,
                  int route,
                  const eacp::Vector<Bridge>& all)
{
    constexpr auto secondsOfStep = 0.4;

    for (auto walker = 0; walker < routes[route].numWalkers(); ++walker)
    {
        auto pace = routes[route].speeds[routes.identityOf({route, walker}).stream];
        auto seconds = routes[route].streamLength() / pace;

        for (auto time = 0.0; time < seconds; time += secondsOfStep)
            if (auto pose = routes.poseAt({route, walker}, time))
                if (isInBridge(pose->position, all))
                    return true;
    }

    return false;
}

bool isSame(const SidewalkRoute& a, const SidewalkRoute& b)
{
    auto isSameLeg =
        [](const Pedestrians::RouteLeg& x, const Pedestrians::RouteLeg& y)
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

struct Changes
{
    Ids removed;
    Ids bent;
};

Changes changesTo(const SidewalkRoutes& routes)
{
    auto changes = Changes {};

    for (auto& before: untouched().getRoutes())
    {
        auto index = routes.find(before.id);

        if (!index)
            changes.removed.add(before.id);
        else if (!isSame(before, routes[*index]))
            changes.bent.add(before.id);
    }

    return changes;
}

Ids routesThrough(const SidewalkRoutes& routes, const eacp::Vector<Bridge>& all)
{
    auto found = Ids {};

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        auto& route = routes[index];

        auto isNearBridge = std::ranges::any_of(
            all,
            [&](const Bridge& bridge)
            {
                return std::ranges::any_of(
                    route.legs,
                    [&](const Pedestrians::RouteLeg& leg)
                    {
                        auto reach = (float) ((leg.endDistance - leg.startDistance)
                                              * leg.stretch);
                        auto place = placeOn(bridge, leg.start);

                        return std::abs(place.offset)
                                   < bridge.halfWidth * 2.f + reach
                               && place.station > bridge.road.start() - 50.f - reach
                               && place.station < bridge.road.end() + 50.f + reach;
                    });
            });

        if (isNearBridge && walksThrough(routes, index, all))
            found.add(route.id);
    }

    return found;
}

std::string listed(const Ids& ids)
{
    auto text = std::string {};

    for (auto id: ids)
        text += " " + std::to_string(id);

    return text;
}

auto tNobody = test("WalkersAtBridges/nobodyWalksThroughABridge") = []
{
    auto before = routesThrough(untouched(), bridges());
    LOG("Routes through a bridge in the data:", listed(before));
    check(before.size() > 10);

    auto after = routesThrough(city()->getSidewalks(), bridges());
    LOG("Routes through a bridge in the city:", listed(after));
    check(after.empty());
};

auto tOthers = test("WalkersAtBridges/onlyRoutesInTheWayChange") = []
{
    auto& routes = city()->getSidewalks();
    auto [removed, bent] = changesTo(routes);
    LOG("Removed:", listed(removed));
    LOG("Bent:", listed(bent));

    check(untouched().getRoutes().size()
          == routes.getRoutes().size() + removed.size());

    // Williamsburg Bridge's anchorage covers the first's sidewalk. A column of the
    // Queensboro Bridge, next to a bench, leaves too little of the second's. The
    // others are the bridges' own footpaths.
    check(removed
          == Ids {411,
                  1108,
                  33791,
                  33801,
                  33806,
                  33811,
                  33816,
                  33826,
                  33831,
                  33846,
                  35651,
                  35655,
                  35671});
    check(bent == Ids {33838});

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        if (std::ranges::find(bent, routes[index].id) != bent.end())
            continue;

        auto before = *untouched().find(routes[index].id);

        for (auto seconds: {0.0, 1234.5})
        {
            auto pose = routes.poseAt({index, 0}, seconds);
            auto expected = untouched().poseAt({before, 0}, seconds);
            check(pose.has_value() == expected.has_value());
            check(!pose
                  || (pose->position == expected->position
                      && pose->heading == expected->heading));
        }
    }
};

void checkGoesRoundSmoothly(const SidewalkRoute& route, const SidewalkRoute& before)
{
    constexpr auto mostStretch = 1.07;

    check(route.length == before.length);
    check(route.seed == before.seed);
    check(route.numWalkers() == before.numWalkers());
    check(route.legs.back().endDistance == before.legs.back().endDistance);

    for (auto index = 0; index < route.legs.size(); ++index)
    {
        auto& leg = route.legs[index];
        check(leg.stretch < mostStretch);

        if (index == 0)
            continue;

        auto& last = route.legs[index - 1];
        auto metres = (last.endDistance - last.startDistance) * last.stretch;
        auto x = last.start.x + last.direction.x * metres - leg.start.x;
        auto z = last.start.z + last.direction.z * metres - leg.start.z;
        check(last.endDistance == leg.startDistance);
        check(std::hypot(x, z) < 0.1);
    }
}

auto tRound = test("WalkersAtBridges/theOthersGoRoundAtTheSameLength") = []
{
    auto& routes = city()->getSidewalks();

    for (auto id: changesTo(routes).bent)
        checkGoesRoundSmoothly(routes[*routes.find(id)],
                               untouched()[*untouched().find(id)]);
};

auto tAside = test("WalkersAtBridges/nobodyStepsAsideIntoAColumn") = []
{
    auto& routes = city()->getSidewalks();
    auto numSeen = 0;

    for (auto id: changesTo(routes).bent)
    {
        auto& route = routes[*routes.find(id)];
        auto viewer = route.legs[route.legs.size() / 2].start;
        auto people = CityPeople {};
        people.start(city());

        for (auto seconds = 0.0; seconds < 120.0; seconds += 0.1)
        {
            people.update({viewer}, seconds);

            for (auto& person: people.getPeople())
                if (isInBridge(person.position, bridges()))
                    check(false);

            numSeen += people.getPeople().size();
        }
    }

    check(numSeen > 1000);
};

auto tLater = test("WalkersAtBridges/anySupportAddedLaterIsKeptFree") = []
{
    // On a sidewalk in Midtown, away from corners.
    constexpr auto midtown = PointXZ {-700.f, -3900.f};
    auto middle = PointXZ {};
    auto nearest = std::numeric_limits<double>::max();

    for (auto& route: untouched().getRoutes())
        for (auto& leg: route.legs)
        {
            auto metres = (leg.endDistance - leg.startDistance) * leg.stretch;
            auto place =
                PointXZ {(float) (leg.start.x + leg.direction.x * metres / 2.0),
                         (float) (leg.start.z + leg.direction.z * metres / 2.0)};
            auto distance = std::hypot(place.x - midtown.x, place.z - midtown.z);

            if (metres > 40.0 && distance < nearest)
            {
                nearest = distance;
                middle = place;
            }
        }

    auto pier = eacp::Vector<Bridge> {
        Bridge {.frame = {middle, 0.f},
                .road = {.points = {{-10.f, 50.f}, {10.f, 50.f}}},
                .halfWidth = 5.f,
                .footprints = {{.length = 0.6f, .width = 0.6f, .top = 60.f}}}};

    auto routes = untouched();
    check(!routesThrough(routes, pier).empty());

    routes.keepOff(pier, city()->getWorld());
    auto [removed, bent] = changesTo(routes);
    LOG("Round a new pier:", listed(bent), ", removed:", listed(removed));
    check(routesThrough(routes, pier).empty());
    check(removed.size() + bent.size() > 0);
    check(removed.size() + bent.size() < 4);
};

auto tTime = test("WalkersAtBridges/areFoundQuickly") = []
{
    constexpr auto numRuns = 5;
    auto quickest = std::numeric_limits<double>::max();
    bridges();

    for (auto run = 0; run < numRuns; ++run)
    {
        auto routes = untouched();
        auto start = std::chrono::steady_clock::now();
        routes.keepOff(bridges(), city()->getWorld());
        auto time = std::chrono::steady_clock::now() - start;
        quickest = std::min(quickest,
                            std::chrono::duration<double, std::milli>(time).count());
    }

    LOG("Keeping people off the bridges takes ", quickest, " ms");
    check(quickest < 200.0);
};
} // namespace WalkersAtBridgesTests
