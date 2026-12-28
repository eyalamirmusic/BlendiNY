#include "TrafficSoak.h"

#include <blendiny/Traffic/Indicators.h>

using namespace nano;
using namespace blendiny::Traffic;

namespace TrafficSoakTests
{
using blendiny::World::PointXZ;
using TrafficTests::graphOf;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;
using TrafficTests::withNext;
using Simulation = blendiny::Traffic::Traffic;

constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto harlem = PointXZ {-1400.f, -10400.f};

double metresBetween(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

Simulation cityTraffic()
{
    return Simulation {*SoakCity::get().graph, SoakCity::get().terrain};
}

bool areSame(const VehicleAppearance& a, const VehicleAppearance& b)
{
    return a.kind == b.kind && a.position == b.position && a.forward == b.forward
           && a.wheelTurn == b.wheelTurn && a.isBraking == b.isBraking
           && a.indicator == b.indicator;
}

bool areSame(const Simulation& a, const Simulation& b)
{
    return std::ranges::equal(a.getAppearances(),
                              b.getAppearances(),
                              [](auto& first, auto& second)
                              { return areSame(first, second); });
}

void checkNoMistakes(const TrafficSoak& soak)
{
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
}

auto tStanding = test("Traffic/runsForMinutesWithoutAMistake") = []
{
    auto soak = TrafficSoak {};
    soak.stayAt(midtown, 3.0 * signalCycleSeconds);

    check(soak.numLinesPassed > 1000);
    checkNoMistakes(soak);
};

auto tAlong = test("Traffic/staysInOrderAroundAMovingViewer") = []
{
    auto soak = TrafficSoak {};
    soak.run(signalCycleSeconds,
             [](double seconds)
             { return SoakCity::get().onBroadway(14000.0 + seconds * 12.0); });

    check(soak.numArrivals > 400);
    checkNoMistakes(soak);
};

auto tSame = test("Traffic/theSamePathGivesTheSameCars") = []
{
    auto first = cityTraffic();
    auto second = cityTraffic();
    auto time = 0.0;
    auto wereSame = true;

    for (auto frame = 0; frame < 2000; ++frame)
    {
        auto seconds = 0.004 * (1 + frame % 9);
        auto viewer = Viewer {.position = {midtown.x, midtown.z - (float) time}};
        time += seconds;
        first.update(viewer, time, seconds);
        second.update(viewer, time, seconds);
        wereSame = wereSame && areSame(first, second);
    }

    check(first.getAppearances().size() > 100);
    check(wereSame);
};

auto tJump = test("Traffic/aJumpAcrossTownFindsTrafficThere") = []
{
    auto soak = TrafficSoak {};
    soak.stayAt(midtown, 10.0);
    soak.step(harlem);

    auto isNearHarlem = [](const VehicleAppearance& car)
    { return metresBetween(car.position, harlem) < 720.0; };

    auto& cars = soak.traffic.getAppearances();
    check(cars.size() > 100);
    check(std::ranges::all_of(cars, isNearHarlem));

    soak.step(midtown);
    soak.stayAt(midtown, 30.0);
    check(cars.size() > 100);
    checkNoMistakes(soak);
};

auto tStall = test("Traffic/aLongStallMovesTheCarsOnlyALittle") = []
{
    auto traffic = cityTraffic();

    auto metresOfUpdate = [&](double seconds)
    {
        auto before = std::map<int, double> {};

        for (auto& vehicle: traffic.getFleet())
            before[vehicle.number] = vehicle.metresTravelled;

        traffic.update({.position = midtown}, 100.0, seconds);
        auto farthest = 0.0;

        for (auto& vehicle: traffic.getFleet())
            if (before.contains(vehicle.number))
                farthest = std::max(
                    farthest, vehicle.metresTravelled - before[vehicle.number]);

        return farthest;
    };

    metresOfUpdate(0.0);
    check(traffic.getAppearances().size() > 100);

    auto farthest = metresOfUpdate(60.0);
    check(farthest > 1.0);
    check(farthest < 12.0 * (Simulation::maxSecondsPerUpdate + 0.05));
};

auto tSmooth = test("Traffic/carsMoveEvenlyBetweenSteps") = []
{
    constexpr auto frameSeconds = 1.0 / 144.0;
    constexpr auto fastest = 13.0;

    auto traffic = cityTraffic();
    auto time = 0.0;
    auto previous = std::map<int, VehicleAppearance> {};
    auto numJumps = 0;
    auto numMoving = 0;
    auto numStuck = 0;

    for (auto frame = 0; frame < 720; ++frame)
    {
        time += frameSeconds;
        traffic.update({.position = midtown}, time, frameSeconds);

        for (auto index = 0; index < traffic.getFleet().size(); ++index)
        {
            auto& vehicle = traffic.getFleet()[index];
            auto& car = traffic.getAppearances()[index];
            auto found = previous.find(vehicle.number);

            // The city's roads meet with gaps of up to 0.1 m.
            auto isAtRoadStart = vehicle.place.distance < 0.5;

            if (found != previous.end() && !isAtRoadStart)
            {
                auto metres = metresBetween(car.position, found->second.position);
                auto isMoving = vehicle.speed > 5.0;
                numJumps += metres > fastest * frameSeconds;
                numMoving += isMoving;
                numStuck += isMoving && metres < 3.0 * frameSeconds;
            }

            previous[vehicle.number] = car;
        }
    }

    check(numMoving > 10000);
    check(numJumps == 0);
    check(numStuck == 0);
};

auto tWalker = test("Traffic/nobodyTakesAJunctionBehindSomeoneOnFoot") = []
{
    auto in = withNext(laneAlong(1, {{0, 0}, {300, 0}}), 2);
    in.node = 1;
    in.stopDistance = 9.f;
    auto graph = graphOf({in, laneAlong(2, {{300, 0}, {500, 0}})});
    auto& terrain = SoakCity::get().terrain;

    // Just past the stop line.
    auto person = PointXZ {293.f, 0.f};
    auto viewer = Viewer {.position = person,
                          .eyeHeight = terrain.heightAt(person) + 1.6f,
                          .isOnFoot = true};

    auto traffic = Simulation {graph, terrain};
    auto numHolds = 0;
    auto nearest = 1000.0;

    auto runFor = [&](double seconds)
    {
        for (auto time = 0.0; time < seconds; time += Simulation::stepSeconds)
        {
            traffic.update(viewer, time, Simulation::stepSeconds);

            for (auto& vehicle: traffic.getFleet())
            {
                if (vehicle.place.road != 0)
                    continue;

                numHolds += !vehicle.holds.empty();
                nearest = std::min(nearest,
                                   person.x - vehicle.place.distance
                                       - vehicle.size().length / 2.0);
            }
        }
    };

    runFor(60.0);
    check(numHolds == 0);
    check(nearest > 1.2 && nearest < 2.5);

    viewer.isOnFoot = false;
    runFor(10.0);
    check(numHolds > 0);
};

auto tIndicators = test("Traffic/indicatorsBlinkOnlyBeforeATurn") = []
{
    auto in = withNext(laneAlong(1, {{0, 0}, {100, 0}}), 2);
    in.node = 1;
    auto graph = graphOf({in, laneAlong(2, {{100, 0}, {150, 50}})});
    auto roads = ActiveRoads::wholeCity(graph);
    check(graph[0].turn == Turn::Right);

    auto countLit = [&](RoadPlace place)
    {
        auto vehicle = Vehicle {};
        vehicle.place = place;
        auto numLit = 0;

        for (auto time = 0; time < 1000; ++time)
            numLit += litIndicatorOf(vehicle, roads, time * 0.01) == Turn::Right;

        return numLit;
    };

    check(countLit({0, 60.0}) == 0);
    check(countLit({0, 70.0}) > 400 && countLit({0, 70.0}) < 600);
    check(countLit({0, 99.0}) > 400);
    check(countLit({1, 1.0}) == 0);
};
} // namespace TrafficSoakTests
