#include "TrafficSoak.h"

#include <blendiny/Traffic/Following.h>

#include <eacp/Core/Utils/Logging.h>

#include <set>

using namespace nano;
using namespace blendiny::Traffic;

namespace SohoTrafficTests
{
using blendiny::World::PointXZ;
using blendiny::World::SohoLanes;
using TrafficTests::TrafficSoak;

constexpr auto greeneStreet = PointXZ {0.f, -73.2f};

// Which of SoHo's streets each vehicle came in on, and which were driven to the end.
struct Crossings
{
    void note(const TrafficSoak& soak)
    {
        auto& fleet = soak.traffic.getFleet();

        for (auto index = 0; index < fleet.size(); ++index)
        {
            auto number = fleet[index].number;
            auto& road = soak.graph()[fleet[index].place.road];

            if (soho.entries.contains(road.id))
                entryOf[number] = road.id;

            if (exits.contains(road.id) && entryOf.contains(number))
                crossed.insert(entryOf[number]);
        }
    }

    static std::set<int> exitsOf(const SohoLanes& soho)
    {
        auto ids = std::set<int> {};

        for (auto& lane: soho.lanes)
            if (lane.next && *lane.next < soho.lanes.front().id)
                ids.insert(*lane.next);

        return ids;
    }

    SohoLanes soho = SohoLanes::create();
    std::set<int> exits = exitsOf(soho);
    std::map<int, int> entryOf;
    std::set<int> crossed;
};

void checkNoMistakes(const TrafficSoak& soak)
{
    check(soak.longestStanding < 2.0 * signalCycleSeconds);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
}

// How many vehicles were on each lane, and how many of them moved over from it.
struct LaneCounts
{
    void note(const TrafficSoak& soak)
    {
        auto& fleet = soak.traffic.getFleet();

        for (auto index = 0; index < fleet.size(); ++index)
        {
            auto lane = soak.laneOf(index);
            seen[lane].insert(fleet[index].number);

            if (fleet[index].isMerging)
                merged[lane].insert(fleet[index].number);
        }
    }

    std::map<int, std::set<int>> seen;
    std::map<int, std::set<int>> merged;
};

LaneCounts countAround(TrafficSoak& soak, PointXZ viewer, int numCycles)
{
    auto counts = LaneCounts {};

    while (soak.time < numCycles * signalCycleSeconds)
    {
        soak.step(viewer);
        counts.note(soak);
    }

    return counts;
}

auto tCanal = test("SohoTraffic/canalStreetsLanesMergeAgain") = []
{
    struct Side
    {
        PointXZ viewer;
        int mainLane = 0;
    };

    constexpr auto numCycles = 4;
    auto sides =
        eacp::Vector<Side> {{{300.f, 330.f}, 3307}, {{-200.f, 260.f}, 11125}};

    for (auto& [viewer, mainLane]: sides)
    {
        auto soak = TrafficSoak {};
        auto counts = countAround(soak, viewer, numCycles);
        check(counts.merged[-mainLane].size() > 2 * numCycles);
        check(counts.seen[mainLane].size() > counts.merged[-mainLane].size());
        checkNoMistakes(soak);
    }
};

auto tWays = test("SohoTraffic/carsTakeEveryLaneOfBroadwayAndBothWaysAtTheFork") = []
{
    using blendiny::World::ExtraLane;
    constexpr auto broadwayLane = 93802;
    constexpr auto wattsLane = 93205;
    constexpr auto laneToGrand = 93203;
    constexpr auto laneToCanal = 93204;
    constexpr auto numCycles = 5;

    auto soak = TrafficSoak {};
    auto counts = countAround(soak, greeneStreet, numCycles);

    for (auto lane: {broadwayLane,
                     ExtraLane::idFor(broadwayLane, 1),
                     ExtraLane::idFor(broadwayLane, 2),
                     wattsLane,
                     laneToGrand,
                     laneToCanal})
        check(counts.seen[lane].size() > numCycles);

    // One that starts for one way never ends up on the other.
    for (auto number: counts.seen[wattsLane])
        check(!counts.seen[laneToGrand].contains(number));

    checkNoMistakes(soak);
};

auto tFork = test("SohoTraffic/carsStayInOneQueueBeforeAFork") = []
{
    using TrafficTests::laneAlong;
    using TrafficTests::withNext;

    auto tile = blendiny::World::Tile {};
    tile.trafficLanes = {withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2),
                         withNext(laneAlong(2, {{100, 0}, {200, 0}}), 3),
                         laneAlong(3, {{200, 0}, {300, 0}}),
                         laneAlong(4, {{200, 0}, {270, 70}})};
    auto lanes = blendiny::World::AvenueLanes {};
    lanes.forks.add({.lane = 2, .next = 4});

    auto graph = RoadGraph {eacp::Vector<blendiny::World::Tile> {tile}, lanes};
    auto first = *graph.find(2);
    auto second = *graph.find(lanes.forks.front().twinId());
    check(graph[first].twin == second && graph[second].twin == first);
    check(graph[second].successor == graph.find(4));
    check(graph[*graph.find(3)].startsBeside == graph.find(4));
    check(graph[first].conflicts.empty() && graph[second].conflicts.empty());

    constexpr auto numVehicles = 1000;
    auto numOnSecond = 0;

    for (auto number = 0; number < numVehicles; ++number)
        numOnSecond += graph.wayOf(number, first) == second;

    check(numOnSecond > 520 && numOnSecond < 540);
    check(graph.wayOf(0, *graph.find(3)) == graph.find(3));

    auto fleet = Fleet {graph};
    auto vehicle = Vehicle {};
    vehicle.place = {second, 60.0};
    fleet.add(vehicle);
    vehicle.place = {first, 30.0};
    fleet.add(vehicle);
    check(fleet.onRoad(first).size() == 2 && fleet.onRoad(second).size() == 2);

    auto roads = ActiveRoads::wholeCity(graph);
    check(findLeader(fleet, roads, 1).has_value());
    check(!findLeader(fleet, roads, 0).has_value());

    // Its rear is still in the way after the fork.
    fleet[0].place = {*graph.find(4), 5.0};
    fleet[1].place = {first, 95.0};
    fleet.updateRoads();
    check(findLeader(fleet, roads, 1).has_value());

    fleet[0].place.distance = 20.0;
    fleet.updateRoads();
    check(!findLeader(fleet, roads, 1).has_value());
};

// LongTrafficSoak stays here for longer.
auto tSoak = test("SohoTraffic/crossesOnEveryStreetWithoutAMistake") = []
{
    constexpr auto numCycles = 4;
    auto soak = TrafficSoak {};
    auto crossings = Crossings {};

    for (auto time = 0.0; time < numCycles * signalCycleSeconds;
         time += TrafficSoak::stepSeconds)
    {
        soak.step(greeneStreet);
        crossings.note(soak);
    }

    eacp::LOG(soak.numLinesPassed,
              " lines passed, longest stand ",
              soak.longestStanding,
              " s");
    check(crossings.crossed.size() == crossings.soho.entries.size());
    check(soak.numLinesPassed > numCycles * 1000);
    checkNoMistakes(soak);
};
} // namespace SohoTrafficTests
