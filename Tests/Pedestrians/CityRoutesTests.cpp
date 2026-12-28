#include "Common.h"

#include <set>

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;

namespace CityRoutesTests
{
const SidewalkRoute& routeWithId(int id)
{
    return cityRoutes()[*cityRoutes().find(id)];
}

auto tCounts = test("CityRoutes/haveTheMeasuredWalkers") = []
{
    auto numRoutes = std::array<int, 5> {};
    auto numWalkers = std::array<int, 5> {};
    auto numLegs = 0;

    for (auto& route: cityRoutes().getRoutes())
    {
        numRoutes[route.id % 5] += 1;
        numWalkers[route.id % 5] += route.numWalkers();
        numLegs += route.legs.size();
    }

    check(cityRoutes().getRoutes().size() == 7168);
    check(numRoutes == std::array {77, 4846, 943, 1214, 88});
    check(numWalkers == std::array {243, 44007, 14488, 19245, 2579});
    check(numLegs == 83170);
};

auto tSections = test("CityRoutes/joinTheirSections") = []
{
    auto starts = std::map<int, std::set<float>> {};

    for (auto& tile: cityTiles())
        for (auto& section: tile.sidewalks)
            starts[section.route].insert(section.start);

    auto numJoined = std::ranges::count_if(
        starts, [](auto& route) { return route.second.size() > 1; });

    check(numJoined == 2739);
    check(starts[1].size() == 2);
};

struct ReferenceRoute
{
    int id = 0;
    bool isLoop = false;
    double length = 0.0;
    int walkersPerStream = 0;
    std::uint32_t seed = 0;
    eacp::Vector<double> speeds;
};

auto tRoutes = test("CityRoutes/matchTheReferenceRoutes") = []
{
    auto references = eacp::Vector<ReferenceRoute> {
        {1, false, 153.6, 10, 2073068531u, {1.549317, 1.384894}},
        {176, false, 76.1, 5, 1097238031u, {1.390376}},
        {236, false, 64.3, 4, 325130859u, {1.387550}},
        {26961, true, 106.8, 3, 3415691844u, {1.523976, 1.280309}}};

    for (auto& reference: references)
    {
        auto& route = routeWithId(reference.id);
        check(route.isLoop == reference.isLoop);
        check(isNear(route.length, reference.length, 1e-9));
        check(route.walkersPerStream == reference.walkersPerStream);
        check(route.seed == reference.seed);

        for (auto stream = 0; stream < reference.speeds.size(); ++stream)
            check(isNear(route.speeds[stream], reference.speeds[stream], 1e-6));
    }

    check(isNear(routeWithId(1).gap, 30.72, 1e-9));
    check(isNear(routeWithId(26961).gap, 35.6, 1e-9));
    check(routeWithId(176).legs.size() == 1);
};

struct ReferenceWalker
{
    RouteWalker walker;
    WalkerIdentity identity;
};

auto tIdentities = test("CityRoutes/matchTheReferenceIdentities") = []
{
    auto references = eacp::Vector<ReferenceWalker> {
        {{*cityRoutes().find(176), 0},
         {1608645733u, 0, 12.6231, 0.473624, 0.067724}},
        {{*cityRoutes().find(236), 1},
         {2279915285u, 0, 48.8991, 5.536698, 0.640251}}};

    for (auto& [walker, expected]: references)
    {
        auto identity = cityRoutes().identityOf(walker);
        check(identity.id == expected.id);
        check(identity.stream == expected.stream);
        check(isNear(identity.phase, expected.phase, 1e-4));
        check(isNear(identity.delay, expected.delay, 1e-6));
        check(isNear(identity.ticket, expected.ticket, 1e-6));
    }
};

struct ReferencePose
{
    int route = 0;
    int walker = 0;
    double seconds = 0.0;
    blendiny::World::PointXZ position;
    double heading = 0.0;
    double distance = 0.0;
};

auto tPoses = test("CityRoutes/matchTheReferencePoses") = []
{
    auto references = eacp::Vector<ReferencePose> {
        {176, 0, 0.0, {1564.550f, 671.411f}, -0.819, 12.760},
        {176, 0, 10.0, {1554.499f, 680.812f}, -0.819, 26.517},
        {176, 0, 45.335, {1518.586f, 714.190f}, -1.659, 75.529},
        {176, 0, 45.607, {1518.345f, 714.078f}, -2.389, 75.628},
        {176, 0, 60.0, {1532.118f, 700.646f}, 2.323, 56.401},
        {236, 1, 10.0, {1190.117f, 234.405f}, 0.199, 63.053}};

    for (auto& expected: references)
    {
        auto route = *cityRoutes().find(expected.route);
        auto pose = cityRoutes().poseAt({route, expected.walker}, expected.seconds);

        check(pose.has_value());
        check(distanceBetween(pose->position, expected.position) < 0.002);
        check(angleBetween(pose->heading, expected.heading) < 0.002);
        check(isNear(pose->distance, expected.distance, 0.002));
    }
};

auto tTurns = test("CityRoutes/nobodyJumpsWhileTurningRound") = []
{
    auto& routes = cityRoutes();
    auto numTurning = 0;
    auto largestJump = 0.0;

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        if (routes[index].isLoop)
            continue;

        auto walker = RouteWalker {index, 0};
        auto step = largestStepAtTurns(routes, walker);
        numTurning += step.change > 0.0;
        largestJump = std::max(largestJump, jumpWithin(routes, walker, step));
    }

    check(numTurning > 1000);
    check(largestJump < 0.006);
};

auto tSeams = test("CityRoutes/sectionsMeetWithinADecimetre") = []
{
    for (auto& route: cityRoutes().getRoutes())
        check(seamsWiderThan(route, 0.1).empty());
};

auto tNear = test("CityRoutes/walkersNearAreThoseWithinTheRadius") = []
{
    constexpr auto centre = blendiny::World::PointXZ {-700.f, -3900.f};
    constexpr auto radius = 123.0;
    constexpr auto seconds = 5000.0;
    auto& routes = cityRoutes();

    auto expected = eacp::Vector<RouteWalker> {};

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        for (auto walker = 0; walker < routes[index].numWalkers(); ++walker)
        {
            auto pose = routes.poseAt({index, walker}, seconds);

            if (pose && distanceBetween(pose->position, centre) <= radius)
                expected.add({index, walker});
        }
    }

    auto found = routes.walkersNear(centre, radius, seconds);
    check(!found.empty());
    check(std::ranges::equal(found, expected, {}, &PosedWalker::walker));
};
} // namespace CityRoutesTests
