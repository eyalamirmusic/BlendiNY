#include "TrafficSoak.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>

using blendiny::World::PointXZ;
using TrafficTests::SoakCity;
using TrafficTests::TrafficSoak;

namespace
{
constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto harlem = PointXZ {-1400.f, -10400.f};
constexpr auto soho = PointXZ {0.f, -73.2f};
constexpr auto viewerSpeed = 12.0;

// Where the longest lane of a highway begins.
PointXZ besideHighway()
{
    using blendiny::Traffic::Road;

    auto fastLength = [](const Road& road)
    { return road.speed > 12.0 ? road.length : 0.0; };

    auto& roads = SoakCity::get().graph->getRoads();
    auto& road = *std::ranges::max_element(roads, std::less {}, fastLength);
    return road.legs.front().start;
}

double millisecondsOf(auto&& work)
{
    auto start = std::chrono::steady_clock::now();
    work();
    auto spent = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli>(spent).count();
}

void print(const char* title, const TrafficSoak::Places& places)
{
    for (auto& [lane, place]: places)
        std::printf("  %s: lane %d at (%.0f, %.0f), %d times, %.1f s\n",
                    title,
                    lane,
                    place.position.x,
                    place.position.z,
                    place.count,
                    place.seconds);
}

void print(const char* title, const TrafficSoak::PairPlaces& places)
{
    for (auto& [lanes, place]: places)
        std::printf("  %s: lanes %d and %d at (%.0f, %.0f), %d pairs\n",
                    title,
                    lanes.first,
                    lanes.second,
                    place.position.x,
                    place.position.z,
                    place.count);
}

void print(const char* name, const TrafficSoak& soak)
{
    std::printf("%s: %.0f cars on average, %d at most, %d arrivals, %d lines "
                "passed, longest stand %.0f s\n",
                name,
                soak.meanVehicles(),
                soak.mostVehicles,
                soak.numArrivals,
                soak.numLinesPassed,
                soak.longestStanding);

    std::printf("  %d turns at %d corners, %.2f m/s at most\n",
                soak.numTurns(),
                (int) soak.turns.size(),
                soak.fastestInCorner);

    print("new in a junction", soak.newInJunction);
    print("on red", soak.passedOnRed);
    print("on red just behind a green", soak.passedRedBehindGreen);
    print("without hold", soak.passedWithoutHold);
    print("jam", soak.jams);

    print("overlap in a junction", soak.overlapsInJunctions);
    print("overlap on roads", soak.overlapsOnRoads);
}

void soakAt(const char* name, PointXZ position, double seconds)
{
    std::printf("At (%.0f, %.0f)\n", position.x, position.z);
    auto soak = TrafficSoak {};
    soak.stayAt(position, 0.1);
    std::printf("First fill: %d cars\n", soak.traffic.getFleet().size());

    for (auto minute = 0; minute * 60.0 < seconds; ++minute)
    {
        soak.stayAt(position, 60.0);
        std::printf(" %d", soak.traffic.getFleet().size());
    }

    std::printf(" cars after each minute\n");
    print(name, soak);
}

void soakAlongBroadway(double seconds)
{
    auto soak = TrafficSoak {};
    soak.run(seconds,
             [](double time)
             { return SoakCity::get().onBroadway(time * viewerSpeed); });
    print("Broadway", soak);
}

// In overlapping circles down Broadway that reach both rivers.
void soakWholeCity(double seconds)
{
    constexpr auto reach = 2200.0;
    constexpr auto metresBetweenPlaces = 2600.0;

    auto& broadway = SoakCity::get().broadway;
    auto length = broadway.back().z - broadway.front().z;

    for (auto metres = 0.0; metres < length; metres += metresBetweenPlaces)
    {
        auto position = SoakCity::get().onBroadway(metres);
        std::printf("At (%.0f, %.0f)\n", position.x, position.z);
        auto soak = TrafficSoak {reach};
        soak.stayAt(position, seconds);
        print("Part of the city", soak);
        std::fflush(stdout);
    }
}

// Stands in the lane that begins nearest to the position.
blendiny::Traffic::PlayerCar parkedNear(PointXZ position)
{
    auto& graph = *SoakCity::get().graph;
    auto poseOf = [&](const blendiny::Traffic::Road& road)
    { return graph.poseAt({*graph.find(road.id), 0.0}); };

    auto metresAway = [&](const blendiny::Traffic::Road& road)
    {
        auto start = poseOf(road).position;
        return std::hypot(start.x - position.x, start.z - position.z);
    };

    auto pose = poseOf(
        *std::ranges::min_element(graph.getRoads(), std::less {}, metresAway));

    return {.position = pose.position,
            .forward = pose.direction,
            .velocity = {},
            .length = 4.9,
            .width = 2.0,
            .roadHeight = SoakCity::get().terrain.heightAt(pose.position)};
}

void timeSteps(PointXZ position,
               double reach,
               const std::optional<blendiny::Traffic::PlayerCar>& playerCar = {})
{
    constexpr auto settlingSteps = 9000;
    constexpr auto measuredSteps = 3000;
    constexpr auto step = blendiny::Traffic::Traffic::stepSeconds;

    auto& city = SoakCity::get();
    auto traffic = blendiny::Traffic::Traffic {*city.graph, city.terrain, reach};
    auto numUpdates = 0;
    auto cars = 0.0;
    auto slowest = 0.0;

    auto update = [&]
    {
        traffic.update({.position = position}, ++numUpdates * step, step, playerCar);
    };

    auto first = millisecondsOf(update);

    while (numUpdates < settlingSteps)
        update();

    auto total = 0.0;

    for (auto count = 0; count < measuredSteps; ++count)
    {
        auto spent = millisecondsOf(update);
        total += spent;
        slowest = std::max(slowest, spent);
        cars += traffic.getFleet().size();
    }

    std::printf("reach %.0f m: %.0f cars, %.3f ms per step, %.3f at most, first "
                "update %.3f\n",
                reach,
                cars / measuredSteps,
                total / measuredSteps,
                slowest,
                first);
}

void timeGraph()
{
    auto tiles = blendiny::World::TileArchive::embedded().loadAll();
    auto lanes = blendiny::World::embeddedAvenueLanes(tiles);
    auto withoutTurns =
        millisecondsOf([&] { blendiny::Traffic::RoadGraph {tiles}; });
    auto withTurns =
        millisecondsOf([&] { blendiny::Traffic::RoadGraph {tiles, lanes}; });
    std::printf(
        "Graph built in %.0f ms, %.0f ms without turns\n", withTurns, withoutTurns);
}
} // namespace

// Takes the simulated minutes per place, 10 if left out, and "without-turns" to use
// the archive's lanes alone.
int main(int numArguments, char** arguments)
{
    auto minutes = numArguments > 1 ? std::atof(arguments[1]) : 10.0;
    auto seconds = minutes * 60.0;
    SoakCity::hasTurns =
        numArguments < 3 || std::string_view {arguments[2]} != "without-turns";
    timeGraph();

    soakAt("Midtown", midtown, seconds);
    soakAt("Harlem", harlem, seconds);
    soakAt("Highway", besideHighway(), seconds);
    soakAt("SoHo", soho, seconds);
    soakAlongBroadway(seconds);

    for (auto reach: {325.0, 475.0})
        timeSteps(midtown, reach);

    std::printf("With the player's car parked in a junction, ");
    timeSteps(midtown, 325.0, parkedNear(midtown));

    soakWholeCity(seconds);
    return 0;
}
