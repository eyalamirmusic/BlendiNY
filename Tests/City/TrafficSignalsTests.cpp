#include <blendiny/City/TrafficSignals.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace TrafficSignalsTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using Render::SignalPost;
using Traffic::StreetAxis;
using World::PointXZ;

using Tiles = eacp::Vector<World::Tile>;

// Of a head that faces the traffic of a road.
constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto facingUptownTraffic = 0.f;
constexpr auto facingEastboundTraffic = -pi / 2.f;

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto junction = PointXZ {4080.f, 80.f};
constexpr auto halfRoad = 6.f;
constexpr auto cornerPole = PointXZ {junction.x + 7.f, junction.z - 7.f};

World::TrafficLane laneIntoTheJunction(int id, PointXZ start, bool isCrosstown)
{
    auto lane = World::TrafficLane {};
    lane.id = id;
    lane.path = {start, junction};
    lane.hasSignal = true;
    lane.isCrosstown = isCrosstown;
    return lane;
}

World::GroundLayer crossingRoads()
{
    constexpr auto size = (float) World::TileKey::sizeInMetres;
    constexpr auto low = size / 2.f - halfRoad;
    constexpr auto high = size / 2.f + halfRoad;

    auto roads = World::GroundLayer {};
    roads.surface = (int) World::Surface::Asphalt;
    roads.points = {{0.f, low},
                    {size, low},
                    {size, high},
                    {0.f, high},
                    {low, 0.f},
                    {high, 0.f},
                    {high, size},
                    {low, size}};
    roads.triangleIndices = {0, 2, 1, 0, 3, 2, 4, 6, 5, 4, 7, 6};
    return roads;
}

World::Furniture signalPole(PointXZ position, const eacp::Vector<float>& headYaws)
{
    auto signal = World::SignalPole {};
    signal.headYaws = headYaws;
    signal.blades.yaws = {pi, pi / 2.f};

    auto pole = World::Furniture {};
    pole.kind = World::FurnitureKind::Signal;
    pole.position = position;
    pole.detail = signal;
    return pole;
}

Tiles junctionWith(const eacp::Vector<World::Furniture>& furniture)
{
    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = {crossingRoads()};
    tile.trafficLanes = {
        laneIntoTheJunction(1, {junction.x, junction.z + 70.f}, false),
        laneIntoTheJunction(2, {junction.x - 70.f, junction.z}, true)};
    tile.furniture = furniture;
    return {tile};
}

Movement::CollisionWorld worldOf(const Tiles& tiles)
{
    return {Movement::GroundLevels {tiles},
            Movement::Footprints {tiles},
            World::Terrain::embedded()};
}

SignalPost onlyPostOf(const Tiles& tiles)
{
    const auto graph = Traffic::RoadGraph {tiles};
    const auto signals = City::trafficSignalsOf(tiles, graph, worldOf(tiles));
    check(signals.size() == 1);
    check(signals.begin()->second.size() == 1);
    return signals.begin()->second.front();
}

auto tYaw = test("TrafficSignals/aYawSaysWhichStreetItFaces") = []
{
    check(City::axisFacedBy(0.f) == StreetAxis::Uptown);
    check(City::axisFacedBy(pi) == StreetAxis::Uptown);
    check(City::axisFacedBy(pi / 2.f) == StreetAxis::Crosstown);
    check(City::axisFacedBy(-pi / 2.f + 0.3f) == StreetAxis::Crosstown);
};

auto tAxes = test("TrafficSignals/eachHeadShowsTheLightOfItsRoad") = []
{
    const auto yaws =
        eacp::Vector<float> {facingUptownTraffic, facingEastboundTraffic};
    const auto post = onlyPostOf(junctionWith({signalPole(cornerPole, yaws)}));

    check(post.heads.size() == 2);

    for (const auto& head: post.heads)
        check(head.axis
              == (head.yaw == facingUptownTraffic ? StreetAxis::Uptown
                                                  : StreetAxis::Crosstown));
};

auto tRoadWins = test("TrafficSignals/aRoadCountsForMoreThanTheYaw") = []
{
    auto tiles = junctionWith({signalPole(cornerPole, {facingUptownTraffic})});
    tiles[0].trafficLanes[0].isCrosstown = true;
    check(onlyPostOf(tiles).heads[0].axis == StreetAxis::Crosstown);

    tiles[0].trafficLanes[0].hasSignal = false;
    check(onlyPostOf(tiles).heads[0].axis == StreetAxis::Uptown);
};

auto tArm = test("TrafficSignals/anArmReachesOverTheRoad") = []
{
    const auto post =
        onlyPostOf(junctionWith({signalPole(cornerPole, {facingUptownTraffic})}));

    check(post.arm.has_value());
    check(post.heads[0].reach < -5.9f);
    check(post.foot.x == cornerPole.x && post.foot.z == cornerPole.z);
};

auto tTree = test("TrafficSignals/aTreeInTheWayLeavesABracket") = []
{
    auto tiles = junctionWith({signalPole(cornerPole, {facingUptownTraffic})});
    auto tree = World::Tree {};
    tree.position = {cornerPole.x - 3.f, cornerPole.z};
    tiles[0].trees = {tree};

    const auto post = onlyPostOf(tiles);
    check(!post.arm.has_value());
    check(std::abs(post.heads[0].reach) < 1.f);
};

auto tBare = test("TrafficSignals/aPoleWithoutHeadsStands") = []
{
    const auto post = onlyPostOf(junctionWith({signalPole(cornerPole, {})}));
    check(post.heads.empty());
    check(!post.arm.has_value());
};

struct SignalledCity
{
    Tiles tiles = World::TileArchive::embedded().loadAll();
    Movement::CollisionWorld world =
        Movement::CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    Traffic::RoadGraph graph {tiles};
    City::TrafficSignals signals = City::trafficSignalsOf(tiles, graph, world);
};

const SignalledCity& signalledCity()
{
    static const auto shared = SignalledCity {};
    return shared;
}

void forEachPost(auto&& visit)
{
    for (const auto& [key, posts]: signalledCity().signals)
        for (const auto& post: posts)
            visit(post);
}

auto tCityPoles = test("TrafficSignals/everyPoleOfTheCityStandsOnThePavement") = []
{
    constexpr auto numPoles = 8640;
    constexpr auto numHeads = 10576;

    const auto& world = signalledCity().world;
    auto posts = 0;
    auto heads = 0;
    auto arms = 0;
    auto misplaced = 0;

    forEachPost(
        [&](const SignalPost& post)
        {
            const auto foot = PointXZ {post.foot.x, post.foot.z};
            ++posts;
            heads += post.heads.size();
            arms += post.arm.has_value();
            misplaced += world.isRoad(foot) || world.getFootprints().contains(foot)
                         || post.foot.y != world.floorHeight(foot);
        });

    LOG(arms, " of ", posts, " poles have a mast arm");
    check(posts == numPoles);
    check(heads == numHeads);
    check(misplaced == 0);
};

auto tCityArms = test("TrafficSignals/everyMastArmHoldsItsHeadOverTheRoad") = []
{
    const auto& world = signalledCity().world;

    forEachPost(
        [&](const SignalPost& post)
        {
            if (!post.arm)
                return;

            const auto& head = post.heads.front();
            const auto sideways = World::localXAxis(head.yaw);
            const auto facing = World::localZAxis(head.yaw);

            check(std::abs(std::hypot(head.reach, post.arm->forward)
                           - Render::MastArm::length)
                  < 0.001f);
            check(world.isRoad({post.foot.x + sideways.x * head.reach
                                    + facing.x * post.arm->forward,
                                post.foot.z + sideways.z * head.reach
                                    + facing.z * post.arm->forward}));
        });
};

struct Agreement
{
    int faceNoRoad = 0;
    int yawDisagrees = 0;
    int facesAnotherAxisToo = 0;
};

auto tCityAgreement = test("TrafficSignals/headsAgreeWithTheRoadsTheyFace") = []
{
    const auto& city = signalledCity();
    const auto roads = City::SignalledRoads {city.graph};
    auto numbers = Agreement {};
    auto roadsByEnd = City::NearbyItems<const Traffic::Road*> {};

    auto endOf = [](const Traffic::Road& road)
    {
        const auto& leg = road.legs.back();
        return PointXZ {leg.start.x + leg.direction.x * (float) leg.length,
                        leg.start.z + leg.direction.z * (float) leg.length};
    };

    for (const auto& road: city.graph.getRoads())
        if (road.hasSignal)
            roadsByEnd.add(endOf(road), &road);

    // Whether drivers who look straight at the head obey the other axis.
    auto isSeenFromAnotherAxis = [&](PointXZ foot, const Render::SignalHead& head)
    {
        constexpr auto junctionSize = 25.f;
        constexpr auto straightAhead = 0.95f;
        const auto facing = World::localZAxis(head.yaw);
        auto isSeen = false;

        roadsByEnd.visitAround(
            foot,
            [&](const Traffic::Road* road)
            {
                const auto end = endOf(*road);
                const auto& direction = road->legs.back().direction;
                isSeen |=
                    road->axis != head.axis
                    && std::hypot(end.x - foot.x, end.z - foot.z) < junctionSize
                    && -(direction.x * facing.x + direction.z * facing.z)
                           > straightAhead;
            });

        return isSeen;
    };

    forEachPost(
        [&](const SignalPost& post)
        {
            const auto foot = PointXZ {post.foot.x, post.foot.z};

            for (const auto& head: post.heads)
            {
                const auto road = roads.facedBy(foot, head.yaw);
                const auto axisOfYaw = City::axisFacedBy(head.yaw);

                numbers.faceNoRoad += !road;
                check(head.axis == (road ? roads[*road].axis : axisOfYaw));

                if (road && roads[*road].axis != axisOfYaw)
                {
                    ++numbers.yawDisagrees;
                    LOG("The yaw of a head at ",
                        foot.x,
                        ", ",
                        foot.z,
                        " disagrees with lane ",
                        roads[*road].id);
                }

                if (isSeenFromAnotherAxis(foot, head))
                {
                    ++numbers.facesAnotherAxisToo;
                    LOG("Lanes of both axes face a head at ", foot.x, ", ", foot.z);
                }
            }
        });

    LOG(numbers.faceNoRoad,
        " heads face no road with a light, the yaw of ",
        numbers.yawDisagrees,
        " disagrees with their road, and ",
        numbers.facesAnotherAxisToo,
        " are seen from roads of both axes");

    check(numbers.faceNoRoad <= 131);
    check(numbers.yawDisagrees <= 7);
    check(numbers.facesAnotherAxisToo <= 10);
};

auto tInstances = test("TrafficSignals/instancesKeepTheTilesOfTheirPoles") = []
{
    const auto& signals = signalledCity().signals;
    const auto tiles = City::signalInstancesOf(signals);

    check(tiles.size() == (int) signals.size());
    check(tiles[0].size() == signals.begin()->second.size());
};
} // namespace TrafficSignalsTests
