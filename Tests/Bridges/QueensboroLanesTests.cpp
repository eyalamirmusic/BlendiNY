#include "Common.h"

#include <blendiny/Traffic/Traffic.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/CurbFleet.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <set>
#include <tuple>

namespace QueensboroLanesTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Traffic::Road;
using Traffic::RoadGraph;

// In driving order.
const std::set<int>& closedLanes()
{
    static const auto lanes = std::set {13887, 3320, 9936, 2471, 1749};
    return lanes;
}

// Leads to nothing but the closed lanes.
constexpr auto laneBefore = 11795;

struct Graphs
{
    static const Graphs& get()
    {
        static const auto graphs = []
        {
            auto tiles = World::TileArchive::embedded().loadAll();
            auto laneTiles = World::laneTilesWithSoho(tiles);
            auto lanes = World::embeddedAvenueLanes(tiles);
            auto openLanes = lanes;
            openLanes.rules.eraseIf(
                [](auto& rule)
                { return rule.isClosed && closedLanes().contains(rule.lane); });

            return Graphs {RoadGraph {laneTiles, openLanes},
                           RoadGraph {laneTiles, lanes}};
        }();
        return graphs;
    }

    RoadGraph open;
    RoadGraph closed;
};

std::set<int> idsOf(const RoadGraph& graph,
                    const eacp::Vector<Traffic::RoadIndex>& roads)
{
    auto ids = std::set<int> {};

    for (auto road: roads)
        ids.insert(graph[road].id);

    return ids;
}

int successorOf(const RoadGraph& graph, const Road& road)
{
    return road.successor ? graph[*road.successor].id : 0;
}

bool isSame(const RoadGraph& graphA,
            const Road& a,
            const RoadGraph& graphB,
            const Road& b)
{
    auto valuesOf = [](const Road& road)
    {
        return std::tuple {road.stream,
                           road.length,
                           road.speed,
                           road.node,
                           road.hasSignal,
                           road.stopDistance,
                           road.clearDistance,
                           road.entryDistance,
                           road.joinsSuccessor,
                           road.turn,
                           road.cornerStart,
                           road.stalls.size()};
    };

    return valuesOf(a) == valuesOf(b)
           && successorOf(graphA, a) == successorOf(graphB, b)
           && idsOf(graphA, a.predecessors) == idsOf(graphB, b.predecessors)
           && idsOf(graphA, a.joiningRoads) == idsOf(graphB, b.joiningRoads)
           && idsOf(graphA, a.conflicts) == idsOf(graphB, b.conflicts);
}

auto tOthers = test("QueensboroLanes/onlyTheLanesUnderThePiersAreClosed") = []
{
    auto& [open, closed] = Graphs::get();
    auto numChanged = 0;

    check(open.getRoads().size() - closed.getRoads().size()
          == (int) closedLanes().size());

    for (auto& road: open.getRoads())
    {
        auto after = closed.find(road.id);
        check(after.has_value() != closedLanes().contains(road.id));

        if (after && road.id != laneBefore)
            numChanged += !isSame(open, road, closed, closed[*after]);
    }

    check(numChanged == 0);
    check(successorOf(open, open[*open.find(laneBefore)]) == 13887);
    check(!closed[*closed.find(laneBefore)].successor);
};

// The id of its lane, how far along it is, and its speed.
using DrivenPlace = std::tuple<int, double, double>;

eacp::Vector<DrivenPlace> placesAfterAMinute(const RoadGraph& graph, float station)
{
    constexpr auto secondsPerFrame = 0.1;

    auto traffic = Traffic::Traffic {graph, manhattan()};
    auto viewer = Traffic::Viewer {.position = bridges()[1].worldAt(0.f, station),
                                   .eyeHeight = 60.f};

    for (auto frame = 1; frame <= 600; ++frame)
        traffic.update(viewer, frame * secondsPerFrame, secondsPerFrame);

    auto places = eacp::Vector<DrivenPlace> {};

    for (auto& vehicle: traffic.getFleet())
        places.add(
            {graph[vehicle.place.road].id, vehicle.place.distance, vehicle.speed});

    std::ranges::sort(places);
    return places;
}

auto tTraffic = test("QueensboroLanes/trafficElsewhereDrivesAsBefore") = []
{
    auto& [open, closed] = Graphs::get();

    for (auto station: {-300.f, 169.f})
    {
        auto before = placesAfterAMinute(open, station);
        auto after = placesAfterAMinute(closed, station);
        auto numBefore = before.size();

        before.eraseIf(
            [](auto& place)
            {
                auto lane = std::get<0>(place);
                return lane == laneBefore || closedLanes().contains(lane);
            });

        LOG(numBefore, " vehicles, and ", after.size(), " without the closed lanes");
        check(after.size() > 0);
        check(after == before);
    }
};

auto tParked = test("QueensboroLanes/noCarIsParkedInAPier") = []
{
    constexpr auto halfACar = 1.f;

    auto tiles = World::TileArchive::embedded().loadAll();
    auto curbFleet = World::CurbFleet::embedded();
    auto numParked = 0;
    auto numInside = 0;

    auto park = [&](World::PointXZ position)
    {
        auto [station, offset] = placeOn(bridges()[1], position);
        ++numParked;

        for (auto& footprint: bridges()[1].footprints)
            numInside += std::abs(station - footprint.station)
                             < footprint.length * 0.5f + halfACar
                         && std::abs(offset - footprint.offset)
                                < footprint.width * 0.5f + halfACar;
    };

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
        {
            for (auto& stall: lane.stalls)
                park(stall.position);

            for (auto& car: curbFleet.carsBeside(lane))
                park(car.position);
        }

    check(numParked > 1000);
    check(numInside == 0);
};
} // namespace QueensboroLanesTests
