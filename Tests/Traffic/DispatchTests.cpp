#include "Common.h"

#include <blendiny/Traffic/Dispatch.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <array>

using namespace nano;
using namespace blendiny::Traffic;
using blendiny::World::PointXZ;

namespace DispatchTests
{
using TrafficTests::directionCosine;
using TrafficTests::graphOf;
using TrafficTests::laneAlong;
using TrafficTests::withNext;

constexpr auto stepSeconds = 0.1;

double metresBetween(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

struct City
{
    City()
    {
        auto tiles = blendiny::World::TileArchive::embedded().loadAll();
        auto names = blendiny::World::CityPlan::embedded().streetNames;

        for (auto& tile: tiles)
            for (auto& segment: tile.streets)
                if (names[segment.street] == "Broadway")
                    broadway.add(segment.start);

        std::ranges::sort(broadway, std::greater {}, &PointXZ::z);
        graph = std::make_unique<RoadGraph>(tiles);
    }

    std::unique_ptr<RoadGraph> graph;

    // From south to north.
    eacp::Vector<PointXZ> broadway;
};

const City& city()
{
    static const auto instance = City {};
    return instance;
}

// Cars keep their distance to the next one but obey no signal or crossing.
void drive(Fleet& fleet, const ActiveRoads& roads)
{
    auto& graph = roads.getGraph();
    auto moves = eacp::Vector<double> {};

    for (auto index = 0; index < fleet.size(); ++index)
    {
        auto& car = fleet[index];
        auto move = car.cruisingSpeed * stepSeconds;

        for (auto [road, start]: roads.walk(car.place.road, 7, 34.0))
        {
            for (auto other: fleet.onRoad(road))
            {
                auto distance =
                    start + fleet[other].place.distance - car.place.distance;
                auto length = (car.size().length + fleet[other].size().length) / 2.0;

                if (other != index && distance > 0.0)
                    move = std::clamp(distance - length - 1.84, 0.0, move);
            }
        }

        moves.add(move);
    }

    for (auto index = 0; index < fleet.size(); ++index)
    {
        auto& car = fleet[index];
        car.metresTravelled += std::max(moves[index], 1.0e-9);
        car.place.distance += moves[index];

        while (car.place.distance > graph[car.place.road].length)
        {
            auto next = roads.successor(car.place.road);

            if (!next)
                break;

            car.place.distance -= graph[car.place.road].length;
            car.place.road = *next;
        }
    }

    fleet.updateRoads();
}

struct Simulation
{
    explicit Simulation(const RoadGraph& graphToUse)
        : graph(graphToUse)
    {
    }

    void update(PointXZ viewer)
    {
        dispatch.update(fleet, {.position = viewer}, stepSeconds);
    }

    void step(PointXZ viewer)
    {
        update(viewer);
        drive(fleet, dispatch.getActiveRoads());
    }

    bool isNew(VehicleIndex index) const
    {
        return fleet[index].metresTravelled == 0.0;
    }

    PointXZ positionOf(VehicleIndex index) const
    {
        return graph.poseAt(fleet[index].place).position;
    }

    const RoadGraph& graph;
    Dispatch dispatch {graph};
    Fleet fleet {graph};
};

// Corners, from the front left one clockwise.
std::array<PointXZ, 4> cornersOf(const Simulation& simulation, VehicleIndex index)
{
    auto [centre, forward] = simulation.graph.poseAt(simulation.fleet[index].place);
    auto size = simulation.fleet[index].size();

    auto corner = [&](float ahead, float right)
    {
        auto x = forward.x * ahead * size.length - forward.z * right * size.width;
        auto z = forward.z * ahead * size.length + forward.x * right * size.width;
        return PointXZ {centre.x + x, centre.z + z};
    };

    return {corner(0.5f, -0.5f),
            corner(0.5f, 0.5f),
            corner(-0.5f, 0.5f),
            corner(-0.5f, -0.5f)};
}

bool isSeparatedAlongSidesOf(const std::array<PointXZ, 4>& a,
                             const std::array<PointXZ, 4>& b)
{
    for (auto side = 0; side < 2; ++side)
    {
        auto axis = PointXZ {a[side + 1].x - a[side].x, a[side + 1].z - a[side].z};
        auto along = [axis](PointXZ point) { return directionCosine(point, axis); };

        auto [lowA, highA] = std::ranges::minmax(a, {}, along);
        auto [lowB, highB] = std::ranges::minmax(b, {}, along);

        if (along(highA) < along(lowB) || along(highB) < along(lowA))
            return true;
    }

    return false;
}

// From the centre, a little further than any corner.
double reachOf(const Vehicle& vehicle)
{
    auto size = vehicle.size();
    return (size.length + size.width) / 2.0;
}

int countNewOverlaps(const Simulation& simulation)
{
    auto count = 0;

    for (auto index = 0; index < simulation.fleet.size(); ++index)
    {
        if (!simulation.isNew(index))
            continue;

        auto position = simulation.positionOf(index);
        auto a = cornersOf(simulation, index);

        for (auto other = 0; other < index; ++other)
        {
            if (metresBetween(position, simulation.positionOf(other))
                > reachOf(simulation.fleet[index])
                      + reachOf(simulation.fleet[other]))
                continue;

            auto b = cornersOf(simulation, other);
            count +=
                !isSeparatedAlongSidesOf(a, b) && !isSeparatedAlongSidesOf(b, a);
        }
    }

    return count;
}

// The mean of the count formula of Docs/Port/Traffic.md section 3.
double expectedFirstFill(const ActiveRoads& roads, RoadIndex index)
{
    auto& road = roads.getGraph()[index];
    auto start = roads.getGraph().poseAt({index, 0.0}).position;
    auto end = roads.getGraph().poseAt({index, road.length}).position;
    auto x = (start.x + end.x) / 2.f;
    auto z = (start.z + end.z) / 2.f;

    auto lastRoad = roads.walk(index, 14, 184.0).back();
    auto ahead = lastRoad.distance + roads.getGraph()[lastRoad.road].length;

    if (!roads.successor(index) || ahead <= 71.0 || road.length <= 26.0)
        return 0.0;

    auto isMidtown = x > -1290.f && x < 326.f && z > -5380.f && z < -2560.f;
    auto isArterial = road.speed >= 9.15;
    auto spacing = isMidtown           ? (isArterial ? 25.0 : 41.0)
                   : road.speed > 12.0 ? 53.0
                   : isArterial        ? 42.0
                                       : 69.0;

    auto first = roads.hasPredecessor(index) ? 10.0 : 16.4;
    auto last = std::min(road.length - std::max(10.0, road.stopDistance + 5.0),
                         ahead - 45.0);

    if (last <= first + 1.0)
        return 0.0;

    auto most = 1.0 + std::floor((last - first) / 13.3);
    auto wanted = road.length / spacing;
    auto fewer = std::floor(wanted);
    auto share = wanted - fewer;

    return (1.0 - share) * std::min(most, fewer)
           + share * std::min(most, fewer + 1.0);
}

constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto harlem = PointXZ {-1400.f, -10400.f};
constexpr auto edgeOfSoho = PointXZ {200.f, -300.f};

auto tFirstFill = test("Dispatch/theFirstFillHasTheExpectedDensity") = []
{
    auto& graph = *city().graph;

    for (auto viewer: {midtown, harlem, edgeOfSoho})
    {
        auto simulation = Simulation {graph};
        simulation.update(viewer);

        auto expected = 0.0;

        for (auto road = 0; road < graph.getRoads().size(); ++road)
            if (simulation.dispatch.getActiveRoads().isActive(road))
                expected +=
                    expectedFirstFill(simulation.dispatch.getActiveRoads(), road);

        auto count = simulation.fleet.size();
        check(count > 50);
        check(TrafficTests::isNear(count, expected, expected * 0.25));
        check(countNewOverlaps(simulation) == 0);
    }
};

auto tArea = test("Dispatch/roadsStayActiveUntilTheViewerIsWellAway") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{10, 10}, {110, 10}}), 2),
                          laneAlong(2, {{110, 10}, {150, 10}})});
    auto simulation = Simulation {graph};
    auto isActiveFrom = [&](float x)
    {
        simulation.update({x, 80.f});
        return simulation.dispatch.getActiveRoads().isActive(0);
    };

    check(!isActiveFrom(-326.f));
    check(simulation.fleet.size() == 0);
    check(isActiveFrom(-324.f));
    check(simulation.fleet.size() > 0);
    check(isActiveFrom(-357.f));
    check(!isActiveFrom(-359.f));
    check(simulation.fleet.size() == 0);
    check(!isActiveFrom(-326.f));
};

auto tDeadEnd = test("Dispatch/carsVanishPastTheLastRoad") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2),
                          laneAlong(2, {{100, 0}, {140, 0}})});
    auto simulation = Simulation {graph};
    simulation.update({0, 100});
    simulation.fleet.removeIf([](const Vehicle&) { return true; });

    auto car = Vehicle {};
    car.place = {1, 39.9};
    simulation.fleet.add(car);
    simulation.update({0, 100});
    check(simulation.fleet.size() == 1);

    simulation.fleet[0].place = {0, 100.1};
    simulation.update({0, 100});
    check(simulation.fleet.size() == 1);

    simulation.fleet[0].place = {1, 40.1};
    simulation.update({0, 100});
    check(simulation.fleet.size() == 0);
};

auto tNearSource = test("Dispatch/aSourceWaitsUntilTheViewerIsAway") = []
{
    auto graph = graphOf({withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2),
                          withNext(laneAlong(2, {{100, 0}, {200, 0}}), 3),
                          laneAlong(3, {{200, 0}, {300, 0}})});
    auto simulation = Simulation {graph};
    auto numArrivals = 0;

    auto runFor = [&](double seconds, PointXZ viewer)
    {
        numArrivals = 0;

        for (auto step = 0; step < seconds / stepSeconds; ++step)
        {
            simulation.update(viewer);

            for (auto index = 0; index < simulation.fleet.size(); ++index)
                numArrivals += simulation.isNew(index);

            drive(simulation.fleet, simulation.dispatch.getActiveRoads());
        }
    };

    runFor(0.1, {16, 47});
    runFor(120.0, {16, 47});
    check(numArrivals == 0);

    runFor(120.0, {16, 49});
    check(numArrivals >= 9 && numArrivals <= 13);
};

struct Snapshot
{
    explicit Snapshot(const Vehicle& vehicle)
        : kind(vehicle.kind)
        , road(vehicle.place.road)
        , distance(vehicle.place.distance)
        , cruisingSpeed(vehicle.cruisingSpeed)
    {
    }

    bool operator==(const Snapshot&) const = default;

    VehicleKind kind;
    RoadIndex road;
    double distance;
    double cruisingSpeed;
};

eacp::Vector<Snapshot> snapshotsOf(const Fleet& fleet)
{
    auto snapshots = eacp::Vector<Snapshot> {};

    for (auto& vehicle: fleet)
        snapshots.add(Snapshot {vehicle});

    return snapshots;
}

auto tSameCars = test("Dispatch/theSamePathGivesTheSameCars") = []
{
    auto first = Simulation {*city().graph};
    auto second = Simulation {*city().graph};
    auto areSame = true;

    for (auto step = 0; step < 1200; ++step)
    {
        auto viewer = PointXZ {midtown.x, midtown.z - 1.f * (float) step};
        first.step(viewer);
        second.step(viewer);
        areSame = areSame && snapshotsOf(first.fleet) == snapshotsOf(second.fleet);
    }

    check(first.fleet.size() > 50);
    check(areSame);
};

// Calls back with a viewer who drives along the street and back.
template <typename Callback>
void driveThereAndBack(const eacp::Vector<PointXZ>& street, Callback&& callback)
{
    constexpr auto metresPerStep = 1.5f;
    auto south = street.front().z;
    auto north = street.back().z;
    auto numSteps = (int) ((south - north) / metresPerStep);

    auto viewerAt = [&](int step)
    {
        auto z = south - metresPerStep * (float) step;
        auto next =
            std::ranges::lower_bound(street, z, std::greater {}, &PointXZ::z);
        return PointXZ {next->x, z};
    };

    for (auto step = 0; step < numSteps; ++step)
        callback(viewerAt(step));

    for (auto step = numSteps; step-- > 0;)
        callback(viewerAt(step));
}

auto tBroadway = test("DispatchAlongBroadway/trafficStaysLevel") = []
{
    auto& broadway = city().broadway;
    auto simulation = Simulation {*city().graph};
    simulation.update(broadway.front());

    struct Lap
    {
        double meanCars = 0.0;
        int mostCars = 0;
    };

    auto nearestArrival = 1.0e9;
    auto numOverlaps = 0;
    auto numArrivals = 0;
    auto laps = eacp::Vector<Lap> {};
    laps.reserve(4);

    for (auto count = 0; count < 4; ++count)
    {
        auto lap = Lap {};
        auto numSteps = 0;

        driveThereAndBack(
            broadway,
            [&](PointXZ viewer)
            {
                drive(simulation.fleet, simulation.dispatch.getActiveRoads());
                simulation.update(viewer);
                numOverlaps += countNewOverlaps(simulation);

                for (auto index = 0; index < simulation.fleet.size(); ++index)
                {
                    if (!simulation.isNew(index))
                        continue;

                    ++numArrivals;
                    nearestArrival = std::min(
                        nearestArrival,
                        metresBetween(simulation.positionOf(index), viewer));
                }

                ++numSteps;
                lap.meanCars += simulation.fleet.size();
                lap.mostCars = std::max(lap.mostCars, simulation.fleet.size());
            });

        lap.meanCars /= numSteps;
        laps.add(lap);
    }

    check(numArrivals > 1000);
    check(nearestArrival >= 48.0);
    check(numOverlaps == 0);

    for (auto& lap: laps)
    {
        check(TrafficTests::isNear(
            lap.meanCars, laps[0].meanCars, laps[0].meanCars * 0.05));
        check(lap.mostCars < laps[0].mostCars * 1.15);
    }
};

int countOnInactiveRoads(const Simulation& simulation)
{
    auto& roads = simulation.dispatch.getActiveRoads();
    return (int) std::ranges::count_if(simulation.fleet,
                                       [&](const Vehicle& car)
                                       { return !roads.isActive(car.place.road); });
}

double farthestCarFrom(const Simulation& simulation, PointXZ viewer)
{
    auto farthest = 0.0;

    for (auto index = 0; index < simulation.fleet.size(); ++index)
        farthest =
            std::max(farthest, metresBetween(simulation.positionOf(index), viewer));

    return farthest;
}

constexpr auto stepsInFiveMinutes = 3000;

double meanCarsOver(Simulation& simulation, PointXZ viewer, int numSteps)
{
    auto total = 0.0;

    for (auto step = 0; step < numSteps; ++step)
    {
        simulation.step(viewer);
        total += simulation.fleet.size();
    }

    return total / numSteps;
}

auto tHeld = test("Dispatch/trafficKeepsItsDensityAroundAStandingViewer") = []
{
    for (auto viewer: {midtown, harlem})
    {
        auto simulation = Simulation {*city().graph};
        simulation.update(viewer);
        auto firstFill = simulation.fleet.size();
        meanCarsOver(simulation, viewer, stepsInFiveMinutes);
        auto settled = meanCarsOver(simulation, viewer, stepsInFiveMinutes);

        // Below the first fill, because no red light holds these cars up.
        check(settled > firstFill * 0.55 && settled < firstFill * 1.1);

        for (auto period = 0; period < 3; ++period)
            check(TrafficTests::isNear(
                meanCarsOver(simulation, viewer, stepsInFiveMinutes),
                settled,
                settled * 0.05));
    }
};

auto tFast = test("Dispatch/crossingTheCityFastLeavesNoCarsBehind") = []
{
    constexpr auto metresPerStep = 20.f;
    auto simulation = Simulation {*city().graph};
    auto farthest = 0.0;
    auto mostCars = 0;
    auto numInactive = 0;
    auto numStepsWithoutCars = 0;
    auto viewer = midtown;
    simulation.update(viewer);
    auto firstFill = simulation.fleet.size();

    auto flyTo = [&](PointXZ destination)
    {
        auto numSteps =
            (int) (metresBetween(viewer, destination) / metresPerStep) + 1;
        auto from = viewer;

        for (auto step = 1; step <= numSteps; ++step)
        {
            auto share = (float) step / (float) numSteps;
            viewer = {std::lerp(from.x, destination.x, share),
                      std::lerp(from.z, destination.z, share)};
            drive(simulation.fleet, simulation.dispatch.getActiveRoads());
            simulation.update(viewer);
            farthest = std::max(farthest, farthestCarFrom(simulation, viewer));
            mostCars = std::max(mostCars, simulation.fleet.size());
            numInactive += countOnInactiveRoads(simulation);
            numStepsWithoutCars += simulation.fleet.size() == 0;
        }
    };

    for (auto round = 0; round < 3; ++round)
    {
        flyTo(harlem);
        flyTo(edgeOfSoho);
        flyTo(midtown);
    }

    // A road can start in the far corner of a tile 358 m away, and lead on from it.
    constexpr auto farthestPossible = 358.0 + 160.0 * 1.415 + 117.0;
    check(farthest < farthestPossible);
    check(numInactive == 0);
    check(numStepsWithoutCars == 0);
    check(mostCars < firstFill * 2);
    check(TrafficTests::isNear(simulation.fleet.size(), firstFill, firstFill * 0.3));

    meanCarsOver(simulation, midtown, stepsInFiveMinutes);
    check(meanCarsOver(simulation, midtown, stepsInFiveMinutes) > firstFill * 0.55);

    simulation.update(harlem);
    check(countOnInactiveRoads(simulation) == 0);
    check(farthestCarFrom(simulation, harlem) < farthestPossible);
    check(simulation.fleet.size() > 100);
};
} // namespace DispatchTests
