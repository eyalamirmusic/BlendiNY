#pragma once

#include "Common.h"

#include <blendiny/Traffic/Traffic.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <map>
#include <memory>

namespace TrafficTests
{
struct SoakCity
{
    using PointXZ = blendiny::World::PointXZ;

    SoakCity()
    {
        auto tiles = blendiny::World::TileArchive::embedded().loadAll();
        auto names = blendiny::World::CityPlan::embedded().streetNames;

        for (auto& tile: tiles)
            for (auto& segment: tile.streets)
                if (names[segment.street] == "Broadway")
                    broadway.add(segment.start);

        std::ranges::sort(broadway, std::less {}, &PointXZ::z);
        auto lanes = hasTurns
                         ? blendiny::World::avenueLanesWithSoho(
                               blendiny::World::embeddedAvenueLanes(tiles), tiles)
                         : blendiny::World::AvenueLanes {};
        graph = std::make_unique<blendiny::Traffic::RoadGraph>(
            blendiny::World::laneTilesWithSoho(tiles), lanes);
    }

    // Set it before the first get().
    static inline auto hasTurns = true;

    static const SoakCity& get()
    {
        static const auto instance = SoakCity {};
        return instance;
    }

    // Down Broadway from its north end.
    PointXZ onBroadway(double metres) const
    {
        auto z = std::min(broadway.front().z + (float) metres, broadway.back().z);
        auto next = std::ranges::lower_bound(broadway, z, std::less {}, &PointXZ::z);
        return {next->x, z};
    }

    std::unique_ptr<blendiny::Traffic::RoadGraph> graph;
    blendiny::World::Terrain terrain = blendiny::World::Terrain::embedded();

    // From north to south.
    eacp::Vector<PointXZ> broadway;
};

// Whether two bodies on the ground cover the same place.
inline bool doOverlap(const blendiny::Traffic::VehicleAppearance& a,
                      const blendiny::Traffic::VehicleAppearance& b)
{
    auto sizeA = sizeOf(a.kind.shell);
    auto sizeB = sizeOf(b.kind.shell);
    auto dx = (double) b.position.x - a.position.x;
    auto dz = (double) b.position.z - a.position.z;
    auto cosine = std::abs(directionCosine(a.forward, b.forward));
    auto sine = std::sqrt(std::max(0.0, 1.0 - cosine * cosine));

    auto isApartAlongSidesOf = [&](blendiny::World::PointXZ forward,
                                   blendiny::Traffic::VehicleSize own,
                                   blendiny::Traffic::VehicleSize other)
    {
        auto along = std::abs(dx * forward.x + dz * forward.z);
        auto across = std::abs(dx * forward.z - dz * forward.x);

        return along * 2.0 >= own.length + other.length * cosine + other.width * sine
               || across * 2.0
                      >= own.width + other.length * sine + other.width * cosine;
    };

    return !isApartAlongSidesOf(a.forward, sizeA, sizeB)
           && !isApartAlongSidesOf(b.forward, sizeB, sizeA);
}

// Runs the traffic of the real city one step at a time and looks for mistakes.
struct TrafficSoak
{
    using Approach = std::pair<blendiny::Traffic::RoadIndex, double>;
    using PointXZ = blendiny::World::PointXZ;
    using RoadIndex = blendiny::Traffic::RoadIndex;
    using Simulation = blendiny::Traffic::Traffic;
    using Vehicle = blendiny::Traffic::Vehicle;
    using VehicleIndex = blendiny::Traffic::VehicleIndex;

    static constexpr auto stepSeconds = Simulation::stepSeconds;

    struct Place
    {
        PointXZ position;
        int count = 0;

        // How long a vehicle stood, or had been let in for.
        double seconds = 0.0;
    };

    // By lane id, or by a pair of them.
    using Places = std::map<int, Place>;
    using PairPlaces = std::map<std::pair<int, int>, Place>;

    explicit TrafficSoak(double reach = blendiny::Traffic::Dispatch::standardReach)
        : traffic(*SoakCity::get().graph, SoakCity::get().terrain, reach)
    {
    }

    // Calls back for the viewer's position, given the seconds since the start.
    template <typename PositionAt>
    void run(double seconds, PositionAt&& positionAt)
    {
        auto stepsToRun = (int) std::lround(seconds / stepSeconds);

        for (auto count = 0; count < stepsToRun; ++count)
            step(positionAt(count * stepSeconds));
    }

    void stayAt(PointXZ position, double seconds)
    {
        run(seconds, [&](double) { return position; });
    }

    void step(PointXZ viewer)
    {
        auto before = linesAheadByNumber();
        time += stepSeconds;
        traffic.update({.position = viewer}, time, stepSeconds, playerCar);

        ++numSteps;
        totalVehicles += traffic.getFleet().size();
        mostVehicles = std::max(mostVehicles, traffic.getFleet().size());

        noteEntries();
        countTurns();
        checkLines(before);
        checkOverlaps();
        checkStanding();
    }

    const blendiny::Traffic::RoadGraph& graph() const
    {
        return *SoakCity::get().graph;
    }

    PointXZ positionOf(VehicleIndex index) const
    {
        return graph().poseAt(traffic.getFleet()[index].place).position;
    }

    int laneOf(VehicleIndex index) const
    {
        return graph()[traffic.getFleet()[index].place.road].id;
    }

    struct LinesAhead
    {
        double metresTravelled = 0.0;

        // How far the front is from each.
        eacp::Vector<Approach> lines;
    };

    LinesAhead linesAhead(const Vehicle& vehicle) const
    {
        auto ahead = LinesAhead {};
        ahead.metresTravelled = vehicle.metresTravelled;
        auto front = vehicle.place.distance + vehicle.size().length / 2.0;

        for (auto [index, start]:
             traffic.getActiveRoads().walk(vehicle.place.road, 5, front + 10.0))
        {
            auto& road = graph()[index];

            if (road.node)
                ahead.lines.add(
                    {index, start + road.length - road.stopDistance - front});
        }

        return ahead;
    }

    std::map<int, LinesAhead> linesAheadByNumber() const
    {
        auto lines = std::map<int, LinesAhead> {};

        for (auto& vehicle: traffic.getFleet())
            lines[vehicle.number] = linesAhead(vehicle);

        return lines;
    }

    void checkLines(const std::map<int, LinesAhead>& before)
    {
        constexpr auto tolerance = -0.01;

        for (auto index = 0; index < traffic.getFleet().size(); ++index)
        {
            auto& vehicle = traffic.getFleet()[index];
            auto found = before.find(vehicle.number);

            if (found == before.end())
            {
                checkNew(index);
                continue;
            }

            auto& previous = found->second;
            auto metres = vehicle.metresTravelled - previous.metresTravelled;

            for (auto [road, clearance]: previous.lines)
                if (clearance >= tolerance && clearance - metres < tolerance)
                    checkPassedLine(index, road);
        }
    }

    static void addTo(Place& place, PointXZ position, double seconds = 0.0)
    {
        place.position = position;
        place.seconds = std::max(place.seconds, seconds);
        ++place.count;
    }

    void checkNew(VehicleIndex index)
    {
        auto& vehicle = traffic.getFleet()[index];
        auto halfLength = vehicle.size().length / 2.0;
        ++numArrivals;

        for (auto [road, clearance]: linesAhead(vehicle).lines)
            if (clearance < 0.0)
                addTo(newInJunction[graph()[road].id], positionOf(index));

        auto place = vehicle.place;
        auto vehiclePosition = positionOf(index);

        for (auto behind = 0; behind < 5; ++behind)
        {
            for (auto joining: graph()[place.road].joiningRoads)
            {
                auto& road = graph()[joining];
                auto rear = place.distance - road.entryDistance - halfLength;

                if (road.node && rear < road.clearDistance - 0.86)
                    addTo(newInJunction[road.id], vehiclePosition);
            }

            auto& predecessors = graph()[place.road].predecessors;

            if (predecessors.empty())
                break;

            place.road = predecessors.front();
            auto& road = graph()[place.road];

            if (road.node && place.distance - halfLength < road.clearDistance - 0.86)
                addTo(newInJunction[road.id], positionOf(index));

            place.distance += road.length;
        }
    }

    void countTurns()
    {
        auto now = std::map<int, RoadIndex> {};

        for (auto& vehicle: traffic.getFleet())
        {
            auto [index, distance] = vehicle.place;
            auto corner = graph()[index].cornerStart;

            if (!corner || distance < *corner)
                continue;

            now[vehicle.number] = index;
            fastestInCorner = std::max(fastestInCorner, vehicle.speed);

            if (!turning.contains(vehicle.number))
                ++turns[graph()[index].id];
        }

        turning = std::move(now);
    }

    int numTurns() const
    {
        auto sum = 0;

        for (auto& [lane, count]: turns)
            sum += count;

        return sum;
    }

    // Junctions taken together are taken by the first signal among them.
    void noteEntries()
    {
        for (auto& vehicle: traffic.getFleet())
        {
            auto& last = lastReleases[vehicle.number];
            auto axis = std::optional<blendiny::Traffic::StreetAxis> {};

            for (auto& hold: vehicle.holds)
            {
                auto& road = graph()[hold.road];

                if (hold.releasedAt <= last || !road.hasSignal)
                    continue;

                axis = axis.value_or(road.axis);
                entries[{vehicle.number, hold.road}] = {*axis, time};
            }

            if (!vehicle.holds.empty())
                last = std::max(last, vehicle.holds.back().releasedAt);
        }
    }

    void checkPassedLine(VehicleIndex index, RoadIndex road)
    {
        using namespace blendiny::Traffic;
        ++numLinesPassed;

        auto& line = graph()[road];
        auto& vehicle = traffic.getFleet()[index];

        auto isForLine = [&](const JunctionHold& hold)
        { return graph()[hold.road].node == line.node; };

        if (std::ranges::none_of(vehicle.holds, isForLine))
            addTo(passedWithoutHold[line.id], positionOf(index));

        if (!line.hasSignal
            || lightFor(line.axis, signalPhaseAt(time)) != SignalLight::Red)
            return;

        auto entry = entries.find({vehicle.number, road});
        auto isBehindGreen =
            entry != entries.end() && entry->second.axis != line.axis;
        auto& places = isBehindGreen ? passedRedBehindGreen : passedOnRed;
        auto secondsInside =
            entry != entries.end() ? time - entry->second.seconds : 0.0;
        addTo(places[line.id], positionOf(index), secondsInside);
    }

    void checkOverlaps()
    {
        auto& cars = traffic.getAppearances();
        auto order = eacp::Vector<int> {};

        for (auto index = 0; index < cars.size(); ++index)
            order.add(index);

        auto xOf = [&](int index) { return cars[index].position.x; };
        std::ranges::sort(order, std::less {}, xOf);

        for (auto first = 0; first < order.size(); ++first)
            for (auto second = first + 1;
                 second < order.size()
                 && xOf(order[second]) - xOf(order[first]) < 10.f;
                 ++second)
                if (doOverlap(cars[order[first]], cars[order[second]]))
                    addOverlap(order[first], order[second]);
    }

    void addOverlap(VehicleIndex a, VehicleIndex b)
    {
        auto& fleet = traffic.getFleet();
        auto numbers = std::minmax({fleet[a].number, fleet[b].number});
        auto isNew = ++overlapSteps[numbers] == 1;

        if (!isNew)
            return;

        auto& places = shareJunction(fleet[a], fleet[b]) ? overlapsInJunctions
                                                         : overlapsOnRoads;
        addTo(places[std::minmax({laneOf(a), laneOf(b)})], positionOf(a));
    }

    // Whether both were let into one junction.
    bool shareJunction(const Vehicle& a, const Vehicle& b) const
    {
        using blendiny::Traffic::JunctionHold;

        auto isHeldByB = [&](const JunctionHold& hold)
        {
            return std::ranges::any_of(
                b.holds,
                [&](const JunctionHold& other)
                { return graph()[hold.road].node == graph()[other.road].node; });
        };

        return std::ranges::any_of(a.holds, isHeldByB);
    }

    // Everyone who stands still, whatever the reason.
    void checkStanding()
    {
        auto& fleet = traffic.getFleet();
        auto kept = std::map<int, double> {};

        for (auto index = 0; index < fleet.size(); ++index)
        {
            if (fleet[index].speed >= 0.1)
                continue;

            auto seconds = standing[fleet[index].number] + stepSeconds;
            kept[fleet[index].number] = seconds;
            longestStanding = std::max(longestStanding, seconds);

            if (seconds > 3.0 * blendiny::Traffic::signalCycleSeconds)
                addTo(jams[laneOf(index)], positionOf(index), seconds);
        }

        standing = std::move(kept);
    }

    double meanVehicles() const { return totalVehicles / std::max(1, numSteps); }

    Simulation traffic;
    std::optional<blendiny::Traffic::PlayerCar> playerCar;
    double time = 0.0;

    int numSteps = 0;
    double totalVehicles = 0.0;
    int mostVehicles = 0;
    int numArrivals = 0;
    int numLinesPassed = 0;

    // By the lane that the junction is entered from.
    Places newInJunction;
    Places passedOnRed;

    // Two axes' signals too close to wait between: the first one decides.
    Places passedRedBehindGreen;
    Places passedWithoutHold;
    PairPlaces overlapsInJunctions;
    PairPlaces overlapsOnRoads;
    Places jams;
    double longestStanding = 0.0;

    // By the lane that turns.
    std::map<int, int> turns;
    double fastestInCorner = 0.0;

private:
    struct Entry
    {
        blendiny::Traffic::StreetAxis axis {};
        double seconds = 0.0;
    };

    // By vehicle number.
    std::map<int, RoadIndex> turning;
    std::map<int, double> standing;
    std::map<int, double> lastReleases;
    std::map<std::pair<int, RoadIndex>, Entry> entries;
    std::map<std::pair<int, int>, int> overlapSteps;
};
} // namespace TrafficTests
