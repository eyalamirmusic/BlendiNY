#include "TrafficSoak.h"

using namespace nano;
using namespace blendiny::Traffic;

namespace PlayerCarTests
{
using blendiny::World::PointXZ;
using blendiny::World::TrafficLane;
using TrafficTests::doOverlap;
using TrafficTests::graphOf;
using TrafficTests::isNear;
using TrafficTests::laneAlong;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;
using TrafficTests::withNext;
using Simulation = blendiny::Traffic::Traffic;

constexpr auto east = PointXZ {1.f, 0.f};
constexpr auto south = PointXZ {0.f, 1.f};
constexpr auto midtown = PointXZ {-700.f, -3900.f};

// Of a saloon, so that the tests can compare it with the traffic.
PlayerCar playerAt(PointXZ position, PointXZ forward, double speed = 0.0)
{
    auto size = sizeOf(VehicleShell::Saloon);

    return {.position = position,
            .forward = forward,
            .velocity = {(float) (forward.x * speed), (float) (forward.z * speed)},
            .length = size.length,
            .width = size.width,
            .roadHeight = SoakCity::get().terrain.heightAt(position)};
}

bool doesHit(const PlayerCar& player, const VehicleAppearance& car)
{
    auto body = VehicleAppearance {};
    body.kind.shell = VehicleShell::Saloon;
    body.position = player.position;
    body.forward = player.forward;
    return doOverlap(body, car);
}

bool hitsAny(const PlayerCar& player, const Simulation& traffic)
{
    return std::ranges::any_of(traffic.getAppearances(),
                               [&](const VehicleAppearance& car)
                               { return doesHit(player, car); });
}

// Traffic on a few roads made up for the test, with the player's car in it.
struct Street
{
    explicit Street(const eacp::Vector<TrafficLane>& lanes)
        : graph(graphOf(lanes))
    {
    }

    void step()
    {
        constexpr auto seconds = Simulation::stepSeconds;

        if (player)
        {
            player->position.x += player->velocity.x * (float) seconds;
            player->position.z += player->velocity.z * (float) seconds;
        }

        time += seconds;
        traffic.update({.position = {150.f, 0.f}}, time, seconds, player);
        hits += player && hitsAny(*player, traffic);
    }

    void run(double seconds)
    {
        for (auto end = time + seconds; time < end;)
            step();
    }

    double frontOf(const Vehicle& vehicle) const
    {
        return graph.poseAt(vehicle.place).position.x + vehicle.size().length / 2.0;
    }

    // The last one whose front is behind a point on the x axis.
    const Vehicle* nearestBefore(double x) const
    {
        auto* nearest = (const Vehicle*) nullptr;

        for (auto& vehicle: traffic.getFleet())
            if (frontOf(vehicle) < x
                && (nearest == nullptr || frontOf(vehicle) > frontOf(*nearest)))
                nearest = &vehicle;

        return nearest;
    }

    double playersRear() const { return player->position.x - player->length / 2.0; }

    double metresTravelled() const
    {
        auto metres = 0.0;

        for (auto& vehicle: traffic.getFleet())
            metres += vehicle.metresTravelled;

        return metres;
    }

    RoadGraph graph;
    Simulation traffic {graph, SoakCity::get().terrain};
    std::optional<PlayerCar> player;
    double time = 0.0;
    int hits = 0;
};

eacp::Vector<TrafficLane> straightRoad()
{
    return {withNext(laneAlong(1, {{0, 0}, {200, 0}}), 2),
            laneAlong(2, {{200, 0}, {400, 0}})};
}

// The junction is from 191 to 209.
eacp::Vector<TrafficLane> roadWithJunction()
{
    auto lanes = straightRoad();
    lanes[0].node = 1;
    lanes[0].stopDistance = 9.f;
    return lanes;
}

int numIn(const Street& street, double from, double to)
{
    auto isInside = [&](const Vehicle& vehicle)
    {
        auto front = street.frontOf(vehicle);
        return front > from && front - vehicle.size().length < to;
    };

    return (int) std::ranges::count_if(street.traffic.getFleet(), isInside);
}

auto tParked = test("PlayerCar/carsStopBehindAParkedOne") = []
{
    auto street = Street {straightRoad()};
    street.player = playerAt({230.f, 0.f}, east);
    street.run(60.0);

    auto* first = street.nearestBefore(street.playersRear());
    check(first != nullptr);
    check(first->speed == 0.0);

    auto free = street.playersRear() - street.frontOf(*first);
    check(free > 2.0 && free < 2.35);
    check(street.hits == 0);

    street.player.reset();
    street.run(10.0);
    check(street.nearestBefore(400.0)->speed > 5.0);
};

auto tFollowing = test("PlayerCar/carsFollowOneThatDrivesTheirWay") = []
{
    constexpr auto speed = 3.0;

    auto street = Street {straightRoad()};
    street.player = playerAt({150.f, 0.f}, east, speed);
    street.run(50.0);

    auto* first = street.nearestBefore(street.playersRear());
    check(first != nullptr);
    check(isNear(first->speed, speed, 0.1));

    auto free = street.playersRear() - street.frontOf(*first);
    check(free > 4.0 && free < 5.5);
    check(street.hits == 0);
};

auto tCrossing = test("PlayerCar/aCarWaitsForOneThatCrossesItsPath") = []
{
    constexpr auto crossingX = 250.0;
    auto numWaiting = 0;

    for (auto metresAway: {16.0, 20.0, 24.0, 28.0})
    {
        auto street = Street {straightRoad()};
        street.run(20.0);

        while (true)
        {
            auto* next = street.nearestBefore(crossingX);

            if (next != nullptr
                && isNear(crossingX - street.frontOf(*next), metresAway, 1.0))
                break;

            street.step();
        }

        auto number = street.nearestBefore(crossingX)->number;
        auto speedOf = [&]
        {
            auto& fleet = street.traffic.getFleet();
            return std::ranges::find(fleet, number, &Vehicle::number)->speed;
        };

        auto before = speedOf();
        auto slowest = before;
        street.player = playerAt({(float) crossingX, -6.f}, south, 2.0);

        for (auto count = 0; count < 200; ++count)
        {
            street.step();
            slowest = std::min(slowest, speedOf());
        }

        numWaiting += slowest < before * 0.6;
        check(street.hits == 0);

        street.run(3.0);
        check(speedOf() > before * 0.8);
    }

    check(numWaiting >= 3);
};

auto tBeside = test("PlayerCar/carsPassOneBesideOrAboveTheirRoad") = []
{
    auto beside = playerAt({230.f, 3.f}, east);
    auto above = playerAt({230.f, 0.f}, east);
    above.roadHeight += 6.f;

    for (auto& player: {beside, above})
    {
        auto alone = Street {straightRoad()};
        auto together = Street {straightRoad()};
        together.player = player;

        // The first fill leaves out what would be too close to the player.
        together.traffic.update({.position = {150.f, 0.f}}, 0.0, 0.0);
        alone.traffic.update({.position = {150.f, 0.f}}, 0.0, 0.0);

        alone.run(40.0);
        together.run(40.0);
        check(alone.metresTravelled() > 0.0);
        check(alone.metresTravelled() == together.metresTravelled());
    }
};

auto tBump = test("PlayerCar/aCarDrivesAwayFromOneThatTouchesItsBack") = []
{
    auto street = Street {straightRoad()};
    street.player = playerAt({230.f, 0.f}, east);
    street.run(40.0);

    auto* first = street.nearestBefore(street.playersRear());
    auto x = street.frontOf(*first) - first->size().length;
    auto number = first->number;
    auto size = sizeOf(VehicleShell::Saloon);
    street.player = playerAt({(float) (x - size.length / 2.0 + 0.2), 0.f}, east);
    street.run(5.0);

    auto& fleet = street.traffic.getFleet();
    check(std::ranges::find(fleet, number, &Vehicle::number)->speed > 5.0);
};

auto tExit = test("PlayerCar/aBlockedWayOutKeepsJunctionsClear") = []
{
    struct Case
    {
        double freeMetres;
        int numThatFit;
    };

    for (auto [freeMetres, numThatFit]: {Case {4.0, 0}, Case {10.0, 1}})
    {
        auto street = Street {roadWithJunction()};
        auto length = sizeOf(VehicleShell::Saloon).length;
        street.player =
            playerAt({(float) (209.0 + freeMetres) + length / 2.f, 0.f}, east);
        street.run(90.0);

        check(numIn(street, 191.1, 209.0) == 0);
        check(numIn(street, 209.0, street.playersRear()) == numThatFit);
        check(numIn(street, 150.0, 191.0) > 2);
        check(street.hits == 0);

        for (auto& vehicle: street.traffic.getFleet())
            check(vehicle.holds.empty());

        street.player.reset();
        street.run(20.0);
        check(numIn(street, 209.0, 400.0) > 2);
    }
};

auto tArrivals = test("PlayerCar/noCarAppearsOnItOrRightAheadOfIt") = []
{
    auto& city = SoakCity::get();
    auto update = [&](Simulation& traffic, const std::optional<PlayerCar>& player)
    { traffic.update({.position = midtown}, 0.0, 0.0, player); };

    auto without = Simulation {*city.graph, city.terrain};
    update(without, {});

    for (auto index = 0; index < without.getFleet().size(); index += 20)
    {
        auto pose = city.graph->poseAt(without.getFleet()[index].place);
        auto player = playerAt(pose.position, pose.direction, 10.0);
        auto traffic = Simulation {*city.graph, city.terrain};
        update(traffic, player);

        for (auto metres = 0; metres <= 20; ++metres)
        {
            auto ahead = player;
            ahead.position.x += player.forward.x * (float) metres;
            ahead.position.z += player.forward.z * (float) metres;
            check(!hitsAny(ahead, traffic));
        }

        check(traffic.getFleet().size() > without.getFleet().size() - 6);
    }
};

auto tNone = test("PlayerCar/oneFarAwayChangesNothing") = []
{
    auto& city = SoakCity::get();
    auto alone = Simulation {*city.graph, city.terrain};
    auto together = Simulation {*city.graph, city.terrain};
    auto far = playerAt({midtown.x, midtown.z - 5000.f}, south, 10.0);
    auto wereSame = true;

    auto areSame = [](const VehicleAppearance& a, const VehicleAppearance& b)
    {
        return a.kind == b.kind && a.position == b.position && a.forward == b.forward
               && a.wheelTurn == b.wheelTurn && a.isBraking == b.isBraking;
    };

    for (auto count = 1; count <= 2700; ++count)
    {
        auto time = count * Simulation::stepSeconds;
        alone.update({.position = midtown}, time, Simulation::stepSeconds);
        together.update({.position = midtown}, time, Simulation::stepSeconds, far);
        wereSame = wereSame
                   && std::ranges::equal(
                       alone.getAppearances(), together.getAppearances(), areSame);
    }

    check(alone.getAppearances().size() > 100);
    check(wereSame);
};

// A road with a signal that ends near the middle of midtown.
RoadIndex midtownApproach()
{
    auto& graph = *SoakCity::get().graph;
    auto best = 0;
    auto nearest = 1.0e9;

    for (auto index = 0; index < graph.getRoads().size(); ++index)
    {
        auto& road = graph[index];
        auto end = graph.poseAt({index, road.length}).position;
        auto metres = std::hypot((double) end.x - midtown.x, end.z - midtown.z);

        if (road.hasSignal && road.successor && road.length > 40.0
            && metres < nearest)
        {
            nearest = metres;
            best = index;
        }
    }

    return best;
}

int numHoldsOf(const TrafficSoak& soak, int node)
{
    auto count = 0;

    for (auto& vehicle: soak.traffic.getFleet())
        for (auto& hold: vehicle.holds)
            count += soak.graph()[hold.road].node == node;

    return count;
}

// Lanes beside the player's car may still use the junction.
int numStandingIn(const TrafficSoak& soak, int node)
{
    auto isStandingIn = [&](const Vehicle& vehicle)
    {
        auto isPastLine = [&](const JunctionHold& hold)
        {
            auto& road = soak.graph()[hold.road];
            return road.node == node
                   && (vehicle.place.road != hold.road
                       || vehicle.place.distance > road.length - road.stopDistance);
        };

        return vehicle.secondsStanding > 2.0
               && std::ranges::any_of(vehicle.holds, isPastLine);
    };

    return (int) std::ranges::count_if(soak.traffic.getFleet(), isStandingIn);
}

auto tSoak = test("PlayerCar/trafficRecoversFromOneParkedInAJunction") = []
{
    constexpr auto leavingSpeed = 6.0;
    constexpr auto leavingMetres = 40.0;

    auto approach = midtownApproach();
    auto soak = TrafficSoak {};
    auto& graph = soak.graph();
    auto node = *graph[approach].node;
    auto place = RoadPlace {approach, graph[approach].length};
    auto hits = 0;

    auto put = [&](double speed)
    {
        auto pose = graph.poseAt(place);
        soak.playerCar = playerAt(pose.position, pose.direction, speed);
    };

    auto step = [&]
    {
        soak.step(midtown);
        hits += soak.playerCar && hitsAny(*soak.playerCar, soak.traffic);
    };

    put(0.0);

    while (soak.time < 1.5 * signalCycleSeconds)
        step();

    check(numStandingIn(soak, node) == 0);
    check(hits == 0);

    for (auto metres = 0.0; metres < leavingMetres;)
    {
        auto move = leavingSpeed * TrafficSoak::stepSeconds;
        metres += move;
        place = soak.traffic.getActiveRoads().advance(place, move);
        put(leavingSpeed);
        step();
    }

    check(hits == 0);
    soak.playerCar.reset();

    auto entered = std::map<int, bool> {};
    auto longestHold = 0.0;
    auto held = 0.0;

    for (auto end = soak.time + 3.0 * signalCycleSeconds; soak.time < end;)
    {
        step();
        held = numHoldsOf(soak, node) > 0 ? held + TrafficSoak::stepSeconds : 0.0;
        longestHold = std::max(longestHold, held);

        for (auto& vehicle: soak.traffic.getFleet())
            for (auto& hold: vehicle.holds)
                if (graph[hold.road].node == node)
                    entered[vehicle.number] = true;
    }

    check(entered.size() > 20);
    check(longestHold < signalCycleSeconds);
    check(soak.overlapsInJunctions.empty());
    check(soak.overlapsOnRoads.empty());
    check(soak.passedOnRed.empty());
    check(soak.passedWithoutHold.empty());
    check(soak.newInJunction.empty());
    check(soak.jams.empty());
};
} // namespace PlayerCarTests
