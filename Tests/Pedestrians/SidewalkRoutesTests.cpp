#include "Common.h"

#include <blendiny/Pedestrians/PersonHash.h>

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;
using blendiny::World::SidewalkSection;
using blendiny::World::Tile;

namespace SidewalkRoutesTests
{
// 20 m to the south.
SidewalkSection firstHalf()
{
    return {.route = 5,
            .start = 0.f,
            .routeLength = 40.f,
            .path = {{100.f, 0.f}, {100.f, 20.f}}};
}

SidewalkSection secondHalf()
{
    return {.route = 5,
            .start = 20.f,
            .routeLength = 40.f,
            .path = {{100.f, 20.f}, {100.f, 40.f}}};
}

SidewalkSection squareLoop()
{
    return {
        .route = 8,
        .routeLength = 40.f,
        .isLoop = true,
        .path = {{0.f, 0.f}, {0.f, 10.f}, {10.f, 10.f}, {10.f, 0.f}, {0.f, 0.f}}};
}

SidewalkRoutes routesOf(eacp::Vector<SidewalkSection> sections)
{
    auto tile = Tile {};
    tile.sidewalks = std::move(sections);
    return SidewalkRoutes {eacp::Vector<Tile> {tile}};
}

auto tHash = test("PersonHash/matchesTheReference") = []
{
    check(personHash(1) == 1753845952u);
    check(personHash(3924584) == 849925646u);
};

auto tJoin = test("SidewalkRoutes/sectionsJoinInAnyOrderAndOnce") = []
{
    auto routes = routesOf({secondHalf(), firstHalf(), secondHalf()});
    check(routes.getRoutes().size() == 1);

    auto& route = routes[0];
    check(route.legs.size() == 2);
    check(route.legs[0].start == PointXZ {100.f, 0.f});
    check(route.legs[1].startDistance == 20.0);
    check(route.legs[1].endDistance == route.length);
    check(routes.find(5) == 0);
    check(!routes.find(4));
    check(!routes.find(6));
};

auto tShortLegs = test("SidewalkRoutes/legsUnderHalfADecimetreAreDropped") = []
{
    auto section = firstHalf();
    section.path = {{0.f, 0.f}, {0.f, 0.f}, {3.f, 4.1f}, {3.f, 20.f}};

    auto routes = routesOf({section});
    auto& legs = routes[0].legs;
    check(legs.size() == 2);
    check(legs[0].endDistance == 5.1);
    check(isNear(legs[0].stretch, std::hypot(3.0, 4.1) / 5.1, 1e-9));
};

auto tHole = test("SidewalkRoutes/walkersInAHoleAreNotShown") = []
{
    auto routes = routesOf({firstHalf()});
    auto numShown = 0;
    auto numHidden = 0;

    for (auto second = 0; second < 600; ++second)
    {
        if (auto pose = routes.poseAt({0, 0}, second))
        {
            ++numShown;
            check(pose->position.z < 20.f);
        }
        else
            ++numHidden;
    }

    check(numShown > 200);
    check(numHidden > 200);
};

auto tLanes = test("SidewalkRoutes/walkersKeepToTheLeftOfTheirWay") = []
{
    auto routes = routesOf({firstHalf(), secondHalf()});

    for (auto second = 0; second < 200; ++second)
    {
        auto pose = routes.poseAt({0, 0}, second);
        check(pose.has_value());

        if (pose->distance < 1.0 || pose->distance > 39.0)
            continue;

        auto isGoingSouth = std::cos(pose->heading) > 0.0;
        auto side = pose->position.x - 100.0;
        check(isNear(isGoingSouth ? side : -side, 0.388, 0.0261));
    }
};

auto tLoop = test("SidewalkRoutes/aLoopIsWalkedBothWaysWithoutJumps") = []
{
    constexpr auto step = 0.05;
    auto routes = routesOf({squareLoop()});
    check(routes[0].numWalkers() == 4);

    for (auto walker = 0; walker < 4; ++walker)
    {
        auto previous = routes.poseAt({0, walker}, 0.0);

        for (auto time = step; time < 60.0; time += step)
        {
            auto pose = routes.poseAt({0, walker}, time);
            check(distanceBetween(pose->position, previous->position) < 0.13);
            check(angleBetween(pose->heading, previous->heading) < 0.1);
            previous = pose;
        }

        auto laterDistance = routes.poseAt({0, walker}, 60.0 + step)->distance;
        auto isForwards = laterDistance > previous->distance;
        check(isForwards == (routes.identityOf({0, walker}).stream == 0));
    }
};
} // namespace SidewalkRoutesTests
