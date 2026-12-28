#include "Dispatch.h"

#include "VehicleKinds.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace blendiny::Traffic
{
namespace
{
// How much further than the reach an active road stays active.
constexpr auto deactivationMargin = 33.0;

constexpr auto arterialSpeed = 9.15;
constexpr auto expresswaySpeed = 12.0;

constexpr auto maxCruisingSpeed = 12.0;
constexpr auto maxTruckSpeed = 8.4;

constexpr auto standingRoomPerVehicle = 13.3;
constexpr auto firstPlaceOnSource = 16.4;

constexpr auto clearanceFromViewer = 3.6;
constexpr auto arrivalDistanceFromViewer = 48.0;
constexpr auto retrySeconds = 1.1;
constexpr auto retrySecondsWhenBackedUp = 4.4;

double distanceBetween(World::PointXZ a, World::PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

double distanceToTile(World::PointXZ point, World::TileKey tile)
{
    auto origin = tile.origin();
    auto outside = [](double value, double start)
    {
        return std::max(
            {0.0, start - value, value - start - World::TileKey::sizeInMetres});
    };

    return std::hypot(outside(point.x, origin.x), outside(point.z, origin.z));
}

bool isArterial(const Road& road)
{
    return road.speed >= arterialSpeed;
}

World::PointXZ endOf(const Road& road)
{
    auto& leg = road.legs.back();
    return {(float) (leg.start.x + leg.direction.x * leg.length),
            (float) (leg.start.z + leg.direction.z * leg.length)};
}

bool isInMidtown(const Road& road)
{
    auto start = road.legs.front().start;
    auto end = endOf(road);
    auto x = ((double) start.x + end.x) / 2.0;
    auto z = ((double) start.z + end.z) / 2.0;

    return x > -1290.0 && x < 326.0 && z > -5380.0 && z < -2560.0;
}

double metresPerVehicle(const Road& road)
{
    if (isInMidtown(road))
        return isArterial(road) ? 25.0 : 41.0;

    if (road.speed > expresswaySpeed)
        return 53.0;

    return isArterial(road) ? 42.0 : 69.0;
}

double secondsPerVehicle(const Road& source, const Road& entry)
{
    if (isInMidtown(entry))
        return isArterial(entry) ? 5.21 : 7.44;

    return isArterial(source) ? 7.17 : 10.8;
}

VehicleMix mixOn(const Road& road)
{
    return isArterial(road) || isInMidtown(road) ? VehicleMix::Busy
                                                 : VehicleMix::Local;
}

double metresAheadFrom(const ActiveRoads& roads, RoadIndex road)
{
    auto last = roads.walk(road, 14, 184.0).back();
    return last.distance + roads.getGraph()[last.road].length;
}

// Where on a road the middle of a new vehicle may be.
struct ArrivalRange
{
    double first = 0.0;
    double last = 0.0;
};

// Keeps the longest vehicle out of every junction, whether or not the roads around
// it are active: it would be there without the junction knowing.
ArrivalRange rangeClearOfJunctions(const RoadGraph& graph, RoadIndex index)
{
    constexpr auto halfOfLongestVehicle = 7.31 / 2.0;
    constexpr auto maxNeighbours = 6;

    auto range =
        ArrivalRange {.first = 0.0, .last = std::numeric_limits<double>::infinity()};
    auto metres = 0.0;
    auto next = std::optional {index};

    for (auto count = 0; next && count <= maxNeighbours; ++count)
    {
        auto& road = graph[*next];

        if (road.node)
            range.last = std::min(range.last,
                                  metres + road.length - road.stopDistance
                                      - halfOfLongestVehicle);

        if (road.mergeStart)
            range.last = std::min(range.last, metres + *road.mergeStart);

        metres += road.metresToSuccessor();
        next = road.successor;
    }

    metres = 0.0;
    auto* after = &graph[index];

    auto stayClearOf = [&](const Road& road)
    {
        if (road.node)
            range.first = std::max(range.first,
                                   road.clearDistance + road.entryDistance
                                       + halfOfLongestVehicle - metres);
    };

    for (auto count = 0; count < maxNeighbours; ++count)
    {
        for (auto joining: after->joiningRoads)
            stayClearOf(graph[joining]);

        if (after->predecessors.empty())
            break;

        after = &graph[after->predecessors.front()];
        stayClearOf(*after);
        metres += after->length;
    }

    return range;
}

// How much longer than elsewhere a source waits between vehicles, and how many times
// fewer the first ones are, so that streets that share their way out do not fill up.
struct Scarcity
{
    double ofFirst = 1.0;
    double ofLater = 1.0;

    // Whether there is such a way out ahead at all.
    bool isShared = false;
};

// How many lanes become one at the end of the road, or one if it does not merge.
int numLanesMerging(const RoadGraph& graph, const Road& road)
{
    auto& target = road.mergeStart ? graph[*road.successor] : road;
    return 1 + target.mergingRoads.size();
}

// How far a source looks at the way its vehicles will take.
struct LookAhead
{
    // The farther they drive before they vanish, the farther ahead matters. The
    // numbers are for the standard reach.
    static LookAhead within(double reach, int maxSuccessors, double metres)
    {
        auto timesStandard = std::max(1.0, reach / Dispatch::standardReach);
        return {(int) std::lround(maxSuccessors * timesStandard),
                metres * timesStandard};
    }

    int maxSuccessors = 0;
    double metres = 0.0;
};

// Whether standing vehicles fill much of one of the roads ahead.
bool isBackedUp(const Fleet& fleet,
                const ActiveRoads& roads,
                RoadIndex start,
                double reach)
{
    auto [maxSuccessors, farthest] = LookAhead::within(reach, 18, 635.0);
    constexpr auto leastVehicles = 3;
    constexpr auto slowSpeed = 1.2;
    constexpr auto standingGap = 1.84;
    constexpr auto shortestQueue = 18.0;
    constexpr auto mostOfRoad = 0.52;

    for (auto [index, distance]: roads.walk(start, maxSuccessors, farthest))
    {
        auto& onRoad = fleet.onRoad(index);

        if (onRoad.size() < leastVehicles)
            continue;

        auto& road = roads.getGraph()[index];
        auto queue = 0.0;

        for (auto vehicle: onRoad)
            if (fleet[vehicle].speed < slowSpeed)
                queue += fleet[vehicle].size().length + standingGap;

        auto end = road.mergeStart.value_or(road.length - road.stopDistance);

        if (queue > std::max(shortestQueue, mostOfRoad * end))
            return true;
    }

    return false;
}

Scarcity scarcityOn(const ActiveRoads& roads, RoadIndex start, double reach)
{
    auto [maxSuccessors, farthestJoin] = LookAhead::within(reach, 11, 490.0);
    constexpr auto whenTurning = 2.2;
    constexpr auto whenJoined = 1.57;
    constexpr auto perFurtherJoin = 1.66;
    constexpr auto mostForFurtherJoins = 3.8;
    constexpr auto perMergingLane = 1.1;

    auto& graph = roads.getGraph();
    auto numJoins = 0;
    auto first = 1.0;
    auto further = 1.0;

    auto isJoinedByOthers = [&](RoadIndex index)
    {
        auto next = roads.successor(index);

        return next
               && std::ranges::any_of(graph[*next].joiningRoads,
                                      [&](RoadIndex other)
                                      {
                                          return other != index
                                                 && graph[other].cornerStart
                                                 && roads.isActive(other);
                                      });
    };

    for (auto [index, distance]: roads.walk(start, maxSuccessors, farthestJoin))
    {
        auto turns = graph[index].cornerStart.has_value();

        if (turns || isJoinedByOthers(index))
        {
            if (++numJoins == 1)
                first = turns ? whenTurning : whenJoined;
            else
                further = std::min(mostForFurtherJoins, further * perFurtherJoin);
        }

        // Whatever comes after it, the merge lets no more through.
        if (auto numLanes = numLanesMerging(graph, graph[index]); numLanes > 1)
        {
            first = perMergingLane * numLanes;
            ++numJoins;
            break;
        }
    }

    return {.ofFirst = first, .ofLater = first * further, .isShared = numJoins > 0};
}

} // namespace

// Adds the vehicles of one update.
class Dispatch::Arrivals
{
public:
    Arrivals(const RoadGraph& graphToUse,
             Fleet& fleetToFill,
             World::PointXZ viewerPosition,
             const std::optional<PlayerCar>& car,
             std::span<const PlayerCar> obstaclesToAvoid)
        : graph(graphToUse)
        , fleet(fleetToFill)
        , viewer(viewerPosition)
        , obstacles(obstaclesToAvoid)
    {
        if (car)
            playerCar = footprintOf(*car);
    }

    // Leaves the place empty when something is in the way.
    void tryAdd(RoadPlace place, LaneRandom& random)
    {
        auto vehicle = vehicleAt(place, random);
        auto footprint = footprintOf(vehicle);

        if (isFree(footprint))
            fleet.add(vehicle);
    }

    bool isOutOfView(RoadPlace place) const
    {
        return distanceBetween(graph.poseAt(place).position, viewer)
               >= arrivalDistanceFromViewer;
    }

    bool hasRoomAtStart(RoadIndex road) const
    {
        auto& onRoad = fleet.onRoad(road);
        return onRoad.empty() || fleet[onRoad.front()].place.distance >= 26.6;
    }

    bool
        isBackedUpAfter(const ActiveRoads& roads, RoadIndex road, double reach) const
    {
        return isBackedUp(fleet, roads, road, reach);
    }

private:
    struct Footprint
    {
        RoadPose pose;
        VehicleSize size;
    };

    // Vehicles side by side in neighbouring lanes may be close, others may not.
    static bool areTooClose(const Footprint& a, const Footprint& b)
    {
        auto dx = (double) a.pose.position.x - b.pose.position.x;
        auto dz = (double) a.pose.position.z - b.pose.position.z;
        auto clearance = 2.17 + (a.size.length + b.size.length) / 2.0;

        if (dx * dx + dz * dz >= clearance * clearance)
            return false;

        auto cosine = (double) a.pose.direction.x * b.pose.direction.x
                      + (double) a.pose.direction.z * b.pose.direction.z;

        if (std::abs(cosine) < 0.98)
            return true;

        auto sidewaysAlong = [&](World::PointXZ direction)
        { return std::abs(direction.x * dz - direction.z * dx); };

        auto sideClearance = (a.size.width + b.size.width) / 2.0 + 0.36;
        return sidewaysAlong(a.pose.direction) < sideClearance
               || sidewaysAlong(b.pose.direction) < sideClearance;
    }

    // The road that the player's car covers now and soon.
    static Footprint footprintOf(const PlayerCar& car)
    {
        constexpr auto seconds = 2.f;

        auto travel =
            World::PointXZ {car.velocity.x * seconds, car.velocity.z * seconds};
        auto middle = World::PointXZ {car.position.x + travel.x / 2.f,
                                      car.position.z + travel.z / 2.f};
        auto length = (float) car.length + std::hypot(travel.x, travel.z);

        return {.pose = {.position = middle, .direction = car.forward},
                .size = {.length = length, .width = (float) car.width}};
    }

    Vehicle vehicleAt(RoadPlace place, LaneRandom& random) const
    {
        auto& road = graph[place.road];
        auto vehicle = Vehicle {};
        vehicle.kind =
            drawVehicleKind(random, mixOn(road), graph.poseAt(place).position);
        vehicle.place = place;

        auto isTruck = vehicle.kind.model == VehicleModel::Truck;
        vehicle.cruisingSpeed =
            std::min(road.speed * (0.876 + 0.176 * random.next()),
                     isTruck ? maxTruckSpeed : maxCruisingSpeed);
        vehicle.speed = vehicle.cruisingSpeed;
        return vehicle;
    }

    Footprint footprintOf(const Vehicle& vehicle) const
    {
        return {graph.poseAt(vehicle.place), vehicle.size()};
    }

    bool isFree(const Footprint& footprint)
    {
        if (distanceBetween(footprint.pose.position, viewer) < clearanceFromViewer)
            return false;

        if (playerCar && areTooClose(footprint, *playerCar))
            return false;

        for (auto& car: obstacles)
            if (isInTheWay(car, footprint.pose, footprint.size))
                return false;

        for (auto index = occupied.size(); index < fleet.size(); ++index)
            occupied.add(footprintOf(fleet[index]));

        return std::ranges::none_of(occupied,
                                    [&](const Footprint& other)
                                    { return areTooClose(footprint, other); });
    }

    const RoadGraph& graph;
    Fleet& fleet;
    World::PointXZ viewer;
    std::optional<Footprint> playerCar;
    std::span<const PlayerCar> obstacles;

    // Of the first vehicles in the fleet, measured when first needed.
    eacp::Vector<Footprint> occupied;
};

Dispatch::Dispatch(const RoadGraph& graph, double reachToUse)
    : activeRoads(graph)
    , reach(reachToUse)
{
    for (auto index = 0; index < graph.getRoads().size(); ++index)
    {
        tiles[graph[index].tile].roads.add(index);
        supplies.add({.random = LaneRandom {graph[index].id}});
    }
}

void Dispatch::update(Fleet& fleet,
                      const Viewer& viewer,
                      double seconds,
                      const std::optional<PlayerCar>& playerCar,
                      std::span<const PlayerCar> obstacles)
{
    elapsed += seconds;
    removeFinished(fleet);

    auto arrivals = Arrivals {
        activeRoads.getGraph(), fleet, viewer.position, playerCar, obstacles};

    if (updateActiveRoads(viewer.position))
    {
        removeFromInactiveRoads(fleet);
        updateSupplies(arrivals);
    }

    for (auto source: sources)
        if (elapsed >= supplies[source].nextArrival)
            feedFrom(source, arrivals);
}

void Dispatch::removeFinished(Fleet& fleet) const
{
    fleet.removeIf(
        [this](const Vehicle& vehicle)
        {
            auto [road, distance] = vehicle.place;
            return distance > activeRoads.getGraph()[road].length
                   && !activeRoads.successor(road);
        });
}

void Dispatch::removeFromInactiveRoads(Fleet& fleet) const
{
    fleet.removeIf([this](const Vehicle& vehicle)
                   { return !activeRoads.isActive(vehicle.place.road); });
}

bool Dispatch::updateActiveRoads(World::PointXZ viewer)
{
    auto hasChanged = false;

    for (auto& [key, tile]: tiles)
    {
        auto limit = tile.isActive ? reach + deactivationMargin : reach;
        auto shouldBeActive = distanceToTile(viewer, key) < limit;

        if (shouldBeActive != tile.isActive)
        {
            setActive(tile, shouldBeActive);
            hasChanged = true;
        }
    }

    return hasChanged;
}

void Dispatch::setActive(TileRoads& tile, bool shouldBeActive)
{
    tile.isActive = shouldBeActive;

    for (auto road: tile.roads)
    {
        activeRoads.setActive(road, shouldBeActive);
        supplies[road] = {.random = LaneRandom {activeRoads.getGraph()[road].id},
                          .needsFirstFill = shouldBeActive};
    }
}

void Dispatch::updateSupplies(Arrivals& arrivals)
{
    sources.clear();

    for (auto& [key, tile]: tiles)
        if (tile.isActive)
            for (auto road: tile.roads)
                updateSupply(road, arrivals);
}

void Dispatch::updateSupply(RoadIndex road, Arrivals& arrivals)
{
    auto& supply = supplies[road];
    auto hasSuccessor = activeRoads.successor(road).has_value();
    auto metresAhead = metresAheadFrom(activeRoads, road);

    auto wasSource = supply.isSource;

    // Vehicles come to a merge, or to the second way at a fork, from the roads
    // before it only.
    if (auto& ahead = activeRoads.getGraph()[road];
        ahead.mergeStart || ahead.isSecondTwin)
    {
        supply = {.random = supply.random};
        return;
    }

    supply.isSource = hasSuccessor && !activeRoads.hasPredecessor(road)
                      && !activeRoads.hasJoiningRoad(road) && metresAhead >= 96.0;

    if (supply.isSource)
    {
        sources.add(road);

        if (!wasSource)
            supply.nextArrival = elapsed + 1.8 + 6.9 * supply.random.next();
    }

    if (supply.needsFirstFill && hasSuccessor && metresAhead > 71.0)
    {
        supply.needsFirstFill = false;
        fill(road, metresAhead, arrivals);
    }
}

void Dispatch::fill(RoadIndex index, double metresAhead, Arrivals& arrivals)
{
    auto& road = activeRoads.getGraph()[index];
    auto& random = supplies[index].random;

    auto clear = rangeClearOfJunctions(activeRoads.getGraph(), index);
    auto first = std::max(
        clear.first, activeRoads.hasPredecessor(index) ? 10.0 : firstPlaceOnSource);
    auto last = std::min({clear.last,
                          road.length - std::max(10.0, road.stopDistance + 5.0),
                          metresAhead - 45.0});

    if (road.length <= 26.0 || last <= first + 1.0)
        return;

    auto room = last - first;
    auto metresEach =
        metresPerVehicle(road) * scarcityOn(activeRoads, index, reach).ofFirst;
    auto wanted = (int) (road.length / metresEach + random.next());
    auto count = std::min(1 + (int) (room / standingRoomPerVehicle), wanted);
    auto slack = room - standingRoomPerVehicle * (count - 1);

    for (auto car = count - 1; car >= 0; --car)
    {
        auto distance = first + standingRoomPerVehicle * car
                        + slack * (car + random.next()) / count;
        arrivals.tryAdd({index, distance}, random);
    }
}

void Dispatch::feedFrom(RoadIndex source, Arrivals& arrivals)
{
    auto& supply = supplies[source];
    auto entry = findEntry(source);

    if (!entry || !arrivals.isOutOfView({source, 0.0})
        || !arrivals.isOutOfView({entry->road, 0.0}) || !arrivals.isOutOfView(*entry)
        || !arrivals.hasRoomAtStart(entry->road))
    {
        supply.nextArrival = elapsed + retrySeconds;
        return;
    }

    auto scarcity = scarcityOn(activeRoads, entry->road, reach);

    if (scarcity.isShared
        && arrivals.isBackedUpAfter(activeRoads, entry->road, reach))
    {
        supply.nextArrival = elapsed + retrySecondsWhenBackedUp;
        return;
    }

    arrivals.tryAdd(*entry, supplies[entry->road].random);

    auto& graph = activeRoads.getGraph();
    auto interval =
        secondsPerVehicle(graph[source], graph[entry->road]) * scarcity.ofLater;
    supply.nextArrival = elapsed + interval * (0.71 + 0.61 * supply.random.next());
}

std::optional<RoadPlace> Dispatch::findEntry(RoadIndex source) const
{
    constexpr auto maxRoadsAhead = 9;
    constexpr auto anyDistance = std::numeric_limits<double>::infinity();

    for (auto [index, distance]:
         activeRoads.walk(source, maxRoadsAhead, anyDistance))
    {
        auto& road = activeRoads.getGraph()[index];

        if (road.length < road.stopDistance + 32.0)
            continue;

        auto clear = rangeClearOfJunctions(activeRoads.getGraph(), index);
        auto place =
            std::max(clear.first,
                     activeRoads.hasPredecessor(index) ? 14.0 : firstPlaceOnSource);

        if (place <= std::min(clear.last, road.length))
            return RoadPlace {index, place};

        if (road.mergeStart)
            break;
    }

    return {};
}
} // namespace blendiny::Traffic
