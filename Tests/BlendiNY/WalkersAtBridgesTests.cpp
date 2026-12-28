#include "Common.h"

#include <CityPeople.h>

#include <blendiny/Bridges/Bridges.h>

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
using Pedestrians::SidewalkRoutes;
using World::PointXZ;

constexpr auto bodyRadius = 0.2f;
constexpr auto personHeight = 2.f;

const eacp::Vector<Bridge>& bridges()
{
    static const auto all = Bridges::allBridges(city()->getWorld().getTerrain());
    return all;
}

// Without what else is in people's way.
const SidewalkRoutes& roundBridges()
{
    static const auto shared = []
    {
        auto routes = untouchedRoutes();
        routes.keepOff(bridges(), {}, city()->getWorld());
        return routes;
    }();
    return shared;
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
            auto ahead = place.station - footprint.station;
            auto aside = place.offset - footprint.offset;
            auto cosine = std::cos(footprint.heading);
            auto sine = std::sin(footprint.heading);
            auto along = std::abs(ahead * cosine + aside * sine);
            auto across = std::abs(aside * cosine - ahead * sine);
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
                auto alongX = to.at.x - from.at.x;
                auto alongZ = to.at.z - from.at.z;
                auto length = std::hypot(alongX, alongZ);
                auto x = place.offset - from.at.x;
                auto fromZ = z - from.at.z;
                auto share = (x * alongX + fromZ * alongZ) / (length * length);

                if (!(share >= 0.f && share <= 1.f))
                    continue;

                auto aside = (fromZ * alongX - x * alongZ) / length;

                if (aside < std::lerp(from.left, to.left, share)
                    || aside > std::lerp(from.right, to.right, share))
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

// Metres across it, with its ramps.
float reachOf(const Bridge& bridge)
{
    constexpr auto withRamps = 110.f;
    return bridge.name == "Brooklyn Bridge" ? withRamps : bridge.halfWidth * 2.f;
}

bool isInBridge(PointXZ point, const eacp::Vector<Bridge>& all)
{
    return std::ranges::any_of(
        all,
        [&](const Bridge& bridge)
        {
            constexpr auto beyondRoad = 60.f;
            auto place = placeOn(bridge, point);

            return std::abs(place.offset) < reachOf(bridge)
                   && place.station > bridge.road.start() - beyondRoad
                   && place.station < bridge.road.end() + beyondRoad
                   && (isInSupport(bridge, place)
                       || isInLowDeck(bridge, place, point));
        });
}

RouteIds routesThrough(const SidewalkRoutes& routes, const eacp::Vector<Bridge>& all)
{
    auto found = RouteIds {};
    auto isInAny = [&](PointXZ point) { return isInBridge(point, all); };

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

                        return std::abs(place.offset) < reachOf(bridge) + reach
                               && place.station > bridge.road.start() - 50.f - reach
                               && place.station < bridge.road.end() + 50.f + reach;
                    });
            });

        if (isNearBridge && walksThrough(routes, index, isInAny))
            found.add(route.id);
    }

    return found;
}

auto tNobody = test("WalkersAtBridges/nobodyWalksThroughABridge") = []
{
    auto before = routesThrough(untouchedRoutes(), bridges());
    LOG("Routes through a bridge in the data:", listed(before));
    check(before.size() > 10);

    auto after = routesThrough(city()->getSidewalks(), bridges());
    LOG("Routes through a bridge in the city:", listed(after));
    check(after.empty());
};

auto tOthers = test("WalkersAtBridges/onlyRoutesInTheWayChange") = []
{
    auto& untouched = untouchedRoutes();
    auto& routes = roundBridges();
    auto [removed, bent] = changesBetween(untouched, routes);
    LOG("Removed:", listed(removed));
    LOG("Bent:", listed(bent));

    check(untouched.getRoutes().size()
          == routes.getRoutes().size() + removed.size());

    // Williamsburg Bridge's anchorage covers the first's sidewalk. A column of the
    // Queensboro Bridge, next to a bench, leaves too little of the second's. The
    // others are the bridges' own footpaths.
    check(removed
          == RouteIds {411,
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
    check(bent == RouteIds {33838});

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        if (std::ranges::find(bent, routes[index].id) != bent.end())
            continue;

        auto before = *untouched.find(routes[index].id);

        for (auto seconds: {0.0, 1234.5})
        {
            auto pose = routes.poseAt({index, 0}, seconds);
            auto expected = untouched.poseAt({before, 0}, seconds);
            check(pose.has_value() == expected.has_value());
            check(!pose
                  || (pose->position == expected->position
                      && pose->heading == expected->heading));
        }
    }
};

auto tRound = test("WalkersAtBridges/theOthersGoRoundAtTheSameLength") = []
{
    auto& before = untouchedRoutes();
    auto& routes = roundBridges();

    for (auto id: changesBetween(before, routes).bent)
        checkGoesRoundSmoothly(routes[*routes.find(id)], before[*before.find(id)]);
};

auto tAside = test("WalkersAtBridges/nobodyStepsAsideIntoAColumn") = []
{
    auto& routes = city()->getSidewalks();
    auto numSeen = 0;

    for (auto id: changesBetween(untouchedRoutes(), roundBridges()).bent)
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

    for (auto& route: untouchedRoutes().getRoutes())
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

    auto routes = untouchedRoutes();
    check(!routesThrough(routes, pier).empty());

    routes.keepOff(pier, {}, city()->getWorld());
    auto [removed, bent] = changesBetween(untouchedRoutes(), routes);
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
        auto routes = untouchedRoutes();
        auto start = std::chrono::steady_clock::now();
        routes.keepOff(bridges(), {}, city()->getWorld());
        auto time = std::chrono::steady_clock::now() - start;
        quickest = std::min(quickest,
                            std::chrono::duration<double, std::milli>(time).count());
    }

    LOG("Keeping people off the bridges takes ", quickest, " ms");
    check(quickest < 200.0);
};
} // namespace WalkersAtBridgesTests
