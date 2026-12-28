#include "CrossingSoak.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;

namespace
{
constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto cycle = blendiny::Traffic::signalCycleSeconds;

const char* nameOf(Yielding yielding)
{
    return yielding == Yielding::On ? "yielding" : "not yielding";
}

template <typename Places>
int countOf(const Places& places)
{
    auto count = 0;

    for (auto& [lane, place]: places)
        count += place.count;

    return count;
}

struct Totals
{
    int numCrossed = 0;
    int numTouching = 0;
    int numTouched = 0;
    int numYielded = 0;
    int numJams = 0;
    int numLinesPassed = 0;
    double longestBlock = 0.0;
    double longestStanding = 0.0;
};

void soakAt(const char* name,
            PointXZ viewer,
            double seconds,
            Yielding yielding,
            Totals& totals)
{
    auto soak = CrossingSoak {yielding};
    soak.run(viewer, seconds);
    auto& cars = soak.cars;

    totals.numCrossed += soak.people.numSetOff;
    totals.numTouching += (int) soak.touching.size();
    totals.numTouched += soak.numTouched();
    totals.numYielded += (int) soak.yielded.size();
    totals.numJams += countOf(cars.jams) > 0;
    totals.numLinesPassed += cars.numLinesPassed;
    totals.longestBlock = std::max(totals.longestBlock, soak.longestBlock);
    totals.longestStanding = std::max(totals.longestStanding, cars.longestStanding);

    std::printf(
        "%s at (%.0f, %.0f), %.0f s, %s: %.0f cars, %.1f people, %d crossed, "
        "%d touched by %d cars, %d cars yielded, longest in a junction %.1f s, "
        "longest stand %.1f s, %d lines passed, %d turns\n",
        name,
        viewer.x,
        viewer.z,
        seconds,
        nameOf(yielding),
        cars.meanVehicles(),
        soak.meanPeople(),
        soak.people.numSetOff,
        soak.numTouched(),
        (int) soak.touching.size(),
        (int) soak.yielded.size(),
        soak.longestBlock,
        cars.longestStanding,
        cars.numLinesPassed,
        cars.numTurns());

    if (!soak.yielded.empty())
        std::printf("  last yielded at %.1f s, (%.1f, %.1f) towards (%.2f, %.2f)\n",
                    soak.lastYielding.seconds,
                    soak.lastYielding.pose.position.x,
                    soak.lastYielding.pose.position.z,
                    soak.lastYielding.pose.direction.x,
                    soak.lastYielding.pose.direction.z);

    std::printf("  mistakes: %d new in a junction, %d on red, %d without hold, %d "
                "overlaps, %d in jams\n",
                countOf(cars.newInJunction),
                countOf(cars.passedOnRed),
                countOf(cars.passedWithoutHold),
                countOf(cars.overlapsInJunctions) + countOf(cars.overlapsOnRoads),
                countOf(cars.jams));
    std::fflush(stdout);
}

// Where cars turn into a street just before a crosswalk that people walk over.
eacp::Vector<PointXZ> cornersWithCrossings()
{
    constexpr auto metresToCrossing = 20.0;
    constexpr auto metresBetweenCorners = 400.f;
    auto found = eacp::Vector<PointXZ> {};

    for (auto& road: TrafficTests::SoakCity::get().graph->getRoads())
    {
        auto place = road.laneEnd;

        auto isNearPlace = [&](PointXZ other)
        { return distanceBetween(place, other) < metresBetweenCorners; };

        if (road.cornerStart && std::ranges::none_of(found, isNearPlace)
            && cityCrossings().crossingsNear(place, metresToCrossing).size() > 1)
            found.add(place);
    }

    return found;
}

double microsecondsPerFrame(PointXZ viewer, Yielding yielding)
{
    constexpr auto settlingFrames = 60 * 60;
    constexpr auto measuredFrames = 60 * 88;
    constexpr auto frameSeconds = 1.0 / 60.0;

    auto& city = TrafficTests::SoakCity::get();
    auto traffic = blendiny::Traffic::Traffic {*city.graph, city.terrain};
    auto people = CrossingWalkers {cityCrossings(), city.terrain};
    auto doYield = yielding == Yielding::On;
    auto start = std::chrono::steady_clock::now();

    for (auto frame = 0; frame < settlingFrames + measuredFrames; ++frame)
    {
        if (frame == settlingFrames)
            start = std::chrono::steady_clock::now();

        auto seconds = frame * frameSeconds;

        if (doYield)
            traffic.setCrossingsInUse(people.getCrossingsInUse());

        traffic.update({.position = viewer}, seconds, frameSeconds);
        people.update(viewer, seconds, doYield ? &traffic : nullptr);
    }

    auto spent = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::micro> {spent}.count()
           / measuredFrames;
}
} // namespace

// Takes "times" to measure the time alone, or else the number of corners, 16 if left
// out.
int main(int numArguments, char** arguments)
{
    if (numArguments > 1 && std::string_view {arguments[1]} == "times")
    {
        for (auto round = 0; round < 3; ++round)
            for (auto yielding: {Yielding::Off, Yielding::On})
                std::printf(
                    "Traffic and crossings, 60 frames a second, %s: %.1f us\n",
                    nameOf(yielding),
                    microsecondsPerFrame(midtown, yielding));

        return 0;
    }

    auto corners = cornersWithCrossings();
    auto numCorners =
        std::min(numArguments > 1 ? std::atoi(arguments[1]) : 16, corners.size());
    std::printf("%d of %d corners\n", numCorners, corners.size());

    for (auto yielding: {Yielding::Off, Yielding::On})
    {
        auto totals = Totals {};
        soakAt("Midtown", midtown, 10.0 * cycle, yielding, totals);
        soakAt("Times Square", {-983.f, -3974.f}, 10.0 * cycle, yielding, totals);
        soakAt("SoHo", {0.f, -154.f}, 10.0 * cycle, yielding, totals);

        for (auto index = 0; index < numCorners; ++index)
            soakAt("Corner",
                   corners[index * corners.size() / numCorners],
                   6.0 * cycle,
                   yielding,
                   totals);

        std::printf(
            "ALL, %s: %d crossed, %d touched, %d touches, %d cars yielded, %d "
            "places with jams, longest in a junction %.1f s, longest stand "
            "%.1f s, %d lines passed\n",
            nameOf(yielding),
            totals.numCrossed,
            totals.numTouched,
            totals.numTouching,
            totals.numYielded,
            totals.numJams,
            totals.longestBlock,
            totals.longestStanding,
            totals.numLinesPassed);
    }

    return 0;
}
