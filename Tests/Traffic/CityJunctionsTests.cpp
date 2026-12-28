#include "DrivingScene.h"

#include <blendiny/World/TileArchive.h>

#include <map>

using namespace nano;
using namespace blendiny::Traffic;

namespace CityJunctionsTests
{
using TrafficTests::DrivingScene;

const RoadGraph& cityGraph()
{
    static const auto graph =
        RoadGraph {blendiny::World::TileArchive::embedded().loadAll()};
    return graph;
}

// Dense traffic on the real roads that start near a lane, fed from the edge.
struct CityTraffic
{
    static constexpr auto stepSeconds = 0.1;

    CityTraffic(int laneId, double radius)
        : scene(cityGraph())
    {
        auto centre = startOf(*scene.graph.find(laneId));
        auto numRoads = scene.graph.getRoads().size();

        for (auto road = 0; road < numRoads; ++road)
        {
            auto start = startOf(road);
            auto distance =
                std::hypot((double) start.x - centre.x, (double) start.z - centre.z);
            scene.roads.setActive(road, distance < radius);
        }

        for (auto road = 0; road < numRoads; ++road)
            if (scene.roads.isActive(road))
                fill(road);
    }

    blendiny::World::PointXZ startOf(RoadIndex road) const
    {
        return scene.graph[road].legs.front().start;
    }

    bool hasQueueSpace(RoadIndex road) const
    {
        return scene.graph[road].length > scene.graph[road].stopDistance + 32.0;
    }

    void fill(RoadIndex road)
    {
        if (!scene.roads.hasPredecessor(road))
            addSource(road);

        if (!hasQueueSpace(road))
            return;

        auto end = scene.graph[road].length - scene.graph[road].stopDistance - 5.0;

        for (auto distance = 16.0; distance < end; distance += 40.0)
            addVehicle(road, distance);
    }

    void addSource(RoadIndex first)
    {
        for (auto [road, start]: scene.roads.walk(first, 8, 500.0))
        {
            if (hasQueueSpace(road))
            {
                sources.add({road, 0.0});
                return;
            }
        }
    }

    void addVehicle(RoadIndex road, double distance)
    {
        auto index = scene.add(road, distance, scene.graph[road].speed);
        auto isTruck = ++numAdded % 4 == 0;

        if (isTruck)
            scene.fleet[index].kind.shell = VehicleShell::BoxTruck;

        standing.add(0.0);
    }

    void feed()
    {
        for (auto& source: sources)
        {
            auto& onRoad = scene.fleet.onRoad(source.road);
            auto isBlocked =
                !onRoad.empty() && scene.fleet[onRoad[0]].place.distance < 26.6;

            if (scene.time < source.nextArrival || isBlocked)
                continue;

            addVehicle(source.road, 14.0);
            source.nextArrival = scene.time + 5.0 + numAdded % 11;
        }
    }

    void run(double seconds)
    {
        while (scene.time < seconds)
            step();
    }

    void step()
    {
        feed();

        auto lastReleases = eacp::Vector<double> {};

        for (auto& vehicle: scene.fleet)
            lastReleases.add(lastReleaseOf(vehicle));

        auto plans = scene.planAll(stepSeconds);
        checkEntries(lastReleases);
        checkHolders();
        updateStanding(plans);
        scene.moveAll(plans, stepSeconds);
        checkLines();
    }

    static double lastReleaseOf(const Vehicle& vehicle)
    {
        return vehicle.holds.empty() ? 0.0 : vehicle.holds.back().releasedAt;
    }

    void checkEntries(const eacp::Vector<double>& lastReleases)
    {
        for (auto index = 0; index < scene.fleet.size(); ++index)
            if (lastReleaseOf(scene.fleet[index]) > lastReleases[index])
                checkEntry(scene.fleet[index], lastReleases[index]);
    }

    // Where the two axes' signals stand too close to wait between, the first decides.
    void checkEntry(const Vehicle& vehicle, double lastRelease)
    {
        auto phase = signalPhaseAt(scene.time);
        auto axis = std::optional<StreetAxis> {};
        ++numEntries;

        for (auto& hold: vehicle.holds)
        {
            auto& road = scene.graph[hold.road];

            if (hold.releasedAt <= lastRelease || !road.hasSignal)
                continue;

            axis = axis.value_or(road.axis);
            numOnRed +=
                road.axis == *axis && lightFor(road.axis, phase) == SignalLight::Red;
        }
    }

    void checkHolders()
    {
        struct Holder
        {
            const Vehicle* vehicle = nullptr;
            const Road* road = nullptr;
        };

        auto holdersByNode = std::map<int, eacp::Vector<Holder>> {};

        for (auto& vehicle: scene.fleet)
        {
            for (auto& hold: vehicle.holds)
            {
                auto& road = scene.graph[hold.road];
                auto& others = holdersByNode[*road.node];

                for (auto& other: others)
                    if (other.road->stream != road.stream
                        && other.vehicle != &vehicle)
                        checkPair(*other.vehicle, *other.road, vehicle, road);

                others.add({&vehicle, &road});
            }
        }
    }

    void checkPair(const Vehicle& a,
                   const Road& roadA,
                   const Vehicle& b,
                   const Road& roadB)
    {
        auto cosine = TrafficTests::directionCosine(roadA.legs.back().direction,
                                                    roadB.legs.back().direction);
        numConflicts += cosine > -0.976 || scene.overlap(a, b);
    }

    void updateStanding(const eacp::Vector<MotionPlan>& plans)
    {
        auto kept = eacp::Vector<double> {};

        for (auto index = 0; index < plans.size(); ++index)
        {
            auto& vehicle = scene.fleet[index];
            auto seconds =
                plans[index].room < 0.01 ? standing[index] + stepSeconds : 0.0;
            longestStanding = std::max(longestStanding, seconds);

            auto moved = vehicle;
            scene.move(moved, plans[index], stepSeconds);

            if (!scene.hasLeft(moved))
                kept.add(seconds);
        }

        standing = std::move(kept);
    }

    void checkLines()
    {
        for (auto index = 0; index < scene.fleet.size(); ++index)
        {
            auto& vehicle = scene.fleet[index];
            auto node = scene.graph[vehicle.place.road].node;

            auto isAtNode = [&](const JunctionHold& hold)
            { return scene.graph[hold.road].node == node; };

            if (node && scene.clearanceOf(index) < -0.001
                && std::ranges::none_of(vehicle.holds, isAtNode))
                ++numWithoutHold;
        }
    }

    struct Source
    {
        RoadIndex road = 0;
        double nextArrival = 0.0;
    };

    DrivingScene scene;
    eacp::Vector<Source> sources;

    // Seconds, by vehicle.
    eacp::Vector<double> standing;
    double longestStanding = 0.0;

    int numAdded = 0;
    int numEntries = 0;
    int numOnRed = 0;
    int numConflicts = 0;
    int numWithoutHold = 0;
};

void checkDenseTrafficKeepsMovingAround(int laneId)
{
    auto traffic = CityTraffic {laneId, 400.0};
    traffic.run(15.0 * 60.0);

    check(traffic.numEntries > 1000);
    check(traffic.numOnRed == 0);
    check(traffic.numWithoutHold == 0);
    check(traffic.numConflicts == 0);
    check(traffic.longestStanding < 3.0 * signalCycleSeconds);
}

// Around junctions that lock up when each is taken on its own or when a steady
// stream never gives way. In two groups, so that ctest can run them side by side.
auto tCity = test("CityJunctions/denseTrafficKeepsMoving") = []
{
    for (auto laneId: {15826, 4221})
        checkDenseTrafficKeepsMovingAround(laneId);
};

auto tMore = test("MoreCityJunctions/denseTrafficKeepsMoving") = []
{
    for (auto laneId: {13288, 16008})
        checkDenseTrafficKeepsMovingAround(laneId);
};
} // namespace CityJunctionsTests
