#include "TrafficSoak.h"

#include <blendiny/Traffic/Following.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace CrossingInUseTests
{
using blendiny::World::PointXZ;
using blendiny::World::TrafficLane;
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::withNext;
using Simulation = blendiny::Traffic::Traffic;

constexpr auto crossingX = 180.0;
constexpr auto halfDepth = 1.61;

// Over a road along the x axis.
CrossingInUse crossingAt(double x)
{
    return {.centre = {(float) x, 0.f},
            .along = {0.f, 1.f},
            .halfSpan = 6.0,
            .halfDepth = halfDepth};
}

eacp::Vector<TrafficLane> straightRoad()
{
    return {withNext(laneAlong(1, {{0, 0}, {200, 0}}), 2),
            laneAlong(2, {{200, 0}, {400, 0}})};
}

Vehicle vehicleAt(double x, double speed)
{
    auto vehicle = Vehicle {};
    vehicle.place = {0, x};
    vehicle.speed = speed;
    vehicle.cruisingSpeed = 7.8;

    // Not new, or it would slow down at once.
    vehicle.metresTravelled = 1.0;
    return vehicle;
}

double halfLengthOf(const Vehicle& vehicle)
{
    return vehicle.size().length / 2.0;
}

// The traffic of the straight road.
struct Street
{
    void run(double seconds)
    {
        for (auto end = time + seconds; time < end;)
        {
            time += Simulation::stepSeconds;
            traffic.update(
                {.position = {150.f, 0.f}}, time, Simulation::stepSeconds, player);
        }
    }

    int numCovering(const CrossingInUse& crossing) const
    {
        return (int) std::ranges::count_if(
            traffic.getFleet(),
            [&](const Vehicle& vehicle)
            {
                auto x = graph.poseAt(vehicle.place).position.x;
                return std::abs(x - crossing.centre.x)
                       < halfLengthOf(vehicle) + crossing.halfDepth - 0.01;
            });
    }

    // From the front of the nearest vehicle behind it.
    double gapBefore(const CrossingInUse& crossing) const
    {
        auto edge = crossing.centre.x - crossing.halfDepth;
        auto gap = 1000.0;

        for (auto& vehicle: traffic.getFleet())
        {
            auto front =
                graph.poseAt(vehicle.place).position.x + halfLengthOf(vehicle);

            if (front <= edge + 0.01)
                gap = std::min(gap, edge - front);
        }

        return gap;
    }

    double metresTravelled() const
    {
        auto metres = 0.0;

        for (auto& vehicle: traffic.getFleet())
            metres += vehicle.metresTravelled;

        return metres;
    }

    RoadGraph graph = graphOf(straightRoad());
    Simulation traffic {graph, SoakCity::get().terrain};
    std::optional<PlayerCar> player;
    double time = 0.0;
};

// Plays the road for up to 100 seconds.
bool waitUntilClear(Street& street, const CrossingInUse& crossing)
{
    for (auto count = 0; count < 3000; ++count)
    {
        if (street.traffic.isClear(crossing))
            return true;

        street.run(Simulation::stepSeconds);
    }

    return false;
}

auto tStop = test("CrossingInUse/aCarStopsJustBeforeIt") = []
{
    auto graph = graphOf(straightRoad());
    auto roads = ActiveRoads::wholeCity(graph);
    auto crossing = crossingAt(crossingX);

    for (auto speed: {0.0, 3.0, 7.8, 12.0})
    {
        auto vehicle = vehicleAt(140.0, speed);
        auto hardest = 0.0;

        for (auto count = 0; count < 900; ++count)
        {
            auto plan = MotionPlan {};
            auto before = vehicle.speed;
            plan.limitSpeed(vehicle.cruisingSpeed);
            limitForCrossing(plan, vehicle, roads, crossing);
            drive(vehicle, plan, roads, Simulation::stepSeconds);

            if (vehicle.speed > 1.0)
                hardest = std::max(
                    hardest, (before - vehicle.speed) / Simulation::stepSeconds);
        }

        auto front = vehicle.place.distance + halfLengthOf(vehicle);
        check(vehicle.speed == 0.0);
        check(isNear(front, crossingX - halfDepth, 0.02));
        check(speed > 7.8 || hardest < 4.5);
        check(canStopBefore(vehicle, roads, crossing));
    }
};

auto tBend = test("CrossingInUse/aCarStopsBeforeOneRoundTheCorner") = []
{
    auto graph =
        graphOf({laneAlong(1, {{0, 0}, {40, 0}, {46, 2}, {48, 8}, {48, 60}})});
    auto roads = ActiveRoads::wholeCity(graph);
    auto crossing = CrossingInUse {.centre = {48.f, 14.f},
                                   .along = {1.f, 0.f},
                                   .halfSpan = 6.0,
                                   .halfDepth = halfDepth};
    auto vehicle = vehicleAt(20.0, 4.9);

    for (auto count = 0; count < 900; ++count)
    {
        auto plan = MotionPlan {};
        plan.limitSpeed(4.9);
        limitForCrossing(plan, vehicle, roads, crossing);
        drive(vehicle, plan, roads, Simulation::stepSeconds);
    }

    auto pose = graph.poseAt(vehicle.place);
    auto front = pose.position.z + pose.direction.z * halfLengthOf(vehicle);
    check(vehicle.speed == 0.0);
    check(front <= 14.0 - halfDepth + 0.02);
    check(front > 14.0 - halfDepth - 1.0);
};

auto tLeave = test("CrossingInUse/aCarThatIsOnItDrivesOn") = []
{
    auto graph = graphOf(straightRoad());
    auto roads = ActiveRoads::wholeCity(graph);
    auto crossing = crossingAt(crossingX);
    auto vehicle = vehicleAt(crossingX, 0.0);
    auto plan = MotionPlan {};
    limitForCrossing(plan, vehicle, roads, crossing);

    check(plan.room == MotionPlan::unlimited);
    check(!canStopBefore(vehicle, roads, crossing));

    vehicle.place.distance = crossingX + halfDepth + halfLengthOf(vehicle) + 0.1;
    check(canStopBefore(vehicle, roads, crossing));
};

auto tClear = test("CrossingInUse/isClearOnlyWhenACarCanStillStop") = []
{
    auto graph = graphOf(straightRoad());
    auto roads = ActiveRoads::wholeCity(graph);
    auto crossing = crossingAt(crossingX);

    auto canStopFrom = [&](double metres, double speed)
    {
        auto vehicle = vehicleAt(0.0, speed);
        vehicle.place.distance =
            crossingX - halfDepth - halfLengthOf(vehicle) - metres;
        return canStopBefore(vehicle, roads, crossing);
    };

    check(canStopFrom(0.0, 0.0));
    check(canStopFrom(12.0, 7.8));
    check(!canStopFrom(5.0, 7.8));
    check(canStopFrom(5.0, 4.0));
};

auto tPlayer = test("CrossingInUse/isNotClearForThePlayersCarEither") = []
{
    auto playerAt = [](double x, double speed)
    {
        return PlayerCar {.position = {(float) x, 0.f},
                          .forward = {1.f, 0.f},
                          .velocity = {(float) speed, 0.f},
                          .length = 4.8,
                          .width = 1.9};
    };

    auto crossing = crossingAt(crossingX);
    check(!canStopBefore(playerAt(crossingX, 0.0), crossing));
    check(canStopBefore(playerAt(crossingX - 6.0, 0.0), crossing));
    check(!canStopBefore(playerAt(crossingX - 6.0, 8.0), crossing));
    check(canStopBefore(playerAt(crossingX - 6.0, -8.0), crossing));
    check(!canStopBefore(playerAt(crossingX + 6.0, -8.0), crossing));

    auto street = Street {};
    street.player = playerAt(crossingX, 0.0);
    street.run(1.0);
    check(!street.traffic.isClear(crossing));
};

auto tTraffic = test("CrossingInUse/theTrafficWaitsAndThenDrivesOn") = []
{
    auto street = Street {};
    auto crossing = crossingAt(crossingX);
    street.run(5.0);
    check(waitUntilClear(street, crossing));
    street.traffic.setCrossingsInUse({crossing});

    for (auto count = 0; count < 60; ++count)
    {
        street.run(1.0);
        check(street.numCovering(crossing) == 0);
        check(street.traffic.isClear(crossing));
    }

    check(isNear(street.gapBefore(crossing), 0.0, 0.05));

    auto before = street.metresTravelled();
    street.traffic.setCrossingsInUse({});
    street.run(5.0);
    check(street.metresTravelled() > before + 10.0);
};

auto tNobody = test("CrossingInUse/nobodyOnACrossingChangesNothing") = []
{
    auto& city = SoakCity::get();
    auto first = Simulation {*city.graph, city.terrain};
    auto second = Simulation {*city.graph, city.terrain};
    auto numCompared = 0;

    for (auto count = 1; count <= 1800; ++count)
    {
        auto seconds = count * Simulation::stepSeconds;
        auto viewer = Viewer {.position = {-700.f, -3900.f}};
        second.setCrossingsInUse({});
        first.update(viewer, seconds, Simulation::stepSeconds);
        second.update(viewer, seconds, Simulation::stepSeconds);
        second.isClear(crossingAt(0.0));
        numCompared += first.getAppearances().size();

        check(std::ranges::equal(
            first.getAppearances(),
            second.getAppearances(),
            [](const VehicleAppearance& a, const VehicleAppearance& b)
            { return a.position == b.position && a.forward == b.forward; }));
    }

    check(numCompared > 100000);
};
} // namespace CrossingInUseTests
