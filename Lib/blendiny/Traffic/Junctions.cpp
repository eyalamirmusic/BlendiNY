#include "Junctions.h"

#include "Merges.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto maxRoadsToJunction = 6;
constexpr auto maxDistanceToLine = 45.0;

// Twice the decelerations, in metres per second squared.
constexpr auto brakingAtLine = 5.7;
constexpr auto hardestExpectedBraking = 7.0;

constexpr auto holdDistance = 0.35;
constexpr auto holdMargin = 0.18;
constexpr auto earlyRelease = 0.86;

constexpr auto oppositeCosine = -0.976;
constexpr auto abreastSpacing = 2.68;
constexpr auto longestVehicle = 7.31;
constexpr auto pathSampleSpacing = 2.0;

constexpr auto exitCheckDistance = 18.0;
constexpr auto standingGap = 1.84;
constexpr auto exitMargin = 0.4;
constexpr auto maxExitRoads = 6;

// Less room than this before the next line is part of the same crossing.
constexpr auto shortestQueueSpace = 13.5;
constexpr auto queueLineTolerance = 0.25;
constexpr auto queueEndTolerance = 3.4;
constexpr auto slowestCrossingSpeed = 5.2;
constexpr auto crossingSpareSeconds = 1.83;

// The first in a street stands no farther than this from the line.
constexpr auto waitingSpeed = 0.4;
constexpr auto farthestWaiting = 7.0;
constexpr auto spaceToEnter = 8.0;
constexpr auto spaceKeptByOthers = 11.0;

// Crossing traffic lets a vehicle in that has given way for this long.
constexpr auto patienceSeconds = 10.0;
constexpr auto standingSpeed = 0.5;
constexpr auto standingClearance = 0.8;

double lengthOf(const Vehicle& vehicle)
{
    return vehicle.size().length;
}

double queueSpaceOf(const Vehicle& vehicle)
{
    return lengthOf(vehicle) + standingGap;
}

double farHalfOf(const Road& road)
{
    return road.clearDistance;
}

double lineOf(const Road& road)
{
    return road.length - road.stopDistance;
}

// Where the queue ends that vehicles may join behind a junction: they wait before a
// merge, and leave space beside it for those that merge.
std::optional<double> queueEndBeforeMerge(const RoadGraph& graph, const Road& road)
{
    constexpr auto spaceBesideMerge = 6.8;

    if (road.mergeStart)
        return road.mergeStart;

    auto end = std::optional<double> {};

    for (auto merging: road.mergingRoads)
    {
        auto start = distanceBeside(graph, {merging, *graph[merging].mergeStart});
        end = std::min(end.value_or(start), start);
    }

    return end ? std::optional {*end - spaceBesideMerge} : std::nullopt;
}

// From where vehicles may stand after the junction at the road's end to the start of
// the successor. Below zero.
double spaceAfterJunction(const Road& road)
{
    return -farHalfOf(road) - exitMargin - road.entryDistance;
}

bool isStandingAtLine(const Vehicle& vehicle, double clearance)
{
    return vehicle.speed < standingSpeed && clearance < standingClearance;
}

// Of the middle of a vehicle, from the road's stop line to the junction's far edge.
eacp::Vector<RoadPose> pathThroughJunction(const RoadGraph& graph, RoadIndex entry)
{
    auto poses = eacp::Vector<RoadPose> {};
    auto metres = graph[entry].stopDistance + farHalfOf(graph[entry]);
    auto place = RoadPlace {entry, std::max(0.0, lineOf(graph[entry]))};

    for (auto travelled = 0.0; travelled <= metres; travelled += pathSampleSpacing)
    {
        while (place.distance > graph[place.road].length
               && graph[place.road].successor)
        {
            place.distance -= graph[place.road].metresToSuccessor();
            place.road = *graph[place.road].successor;
        }

        poses.add(graph.poseAt(place));
        place.distance += pathSampleSpacing;
    }

    return poses;
}

bool areOpposite(World::PointXZ a, World::PointXZ b)
{
    return (double) a.x * b.x + (double) a.z * b.z < oppositeCosine;
}

bool areApart(const RoadPose& a, const RoadPose& b)
{
    auto metres = std::hypot((double) a.position.x - b.position.x,
                             (double) a.position.z - b.position.z);

    return metres > longestVehicle
           || (metres > abreastSpacing && areOpposite(a.direction, b.direction));
}

bool stayApart(const eacp::Vector<RoadPose>& a, const eacp::Vector<RoadPose>& b)
{
    auto isApartFromAll = [&](const RoadPose& pose)
    {
        return std::ranges::all_of(
            b, [&](const RoadPose& other) { return areApart(pose, other); });
    };

    return std::ranges::all_of(a, isApartFromAll);
}
} // namespace

Junctions::Junctions(const ActiveRoads& roadsToUse)
    : roads(roadsToUse)
    , graph(roadsToUse.getGraph())
{
}

void Junctions::beginStep(Fleet& fleet, double citySeconds, double stepSeconds)
{
    now = citySeconds;
    step = stepSeconds;
    holders.clear();
    claims.clear();

    for (auto index = 0; index < fleet.size(); ++index)
    {
        auto& vehicle = fleet[index];
        vehicle.holds.eraseIf(
            [&](const JunctionHold& hold)
            { return vehicle.metresTravelled >= hold.releasedAt; });

        vehicle.secondsStanding =
            vehicle.speed < waitingSpeed ? vehicle.secondsStanding + step : 0.0;

        for (auto& hold: vehicle.holds)
            holders.add({index, hold.road});

        addClaim(vehicle, index);
    }
}

void Junctions::addClaim(const Vehicle& vehicle, VehicleIndex index)
{
    if (vehicle.secondsGivingWay < patienceSeconds)
        return;

    auto crossing = nextCrossing(vehicle);

    if (crossing.empty() || isStoppedBySignal(vehicle, crossing))
        return;

    for (auto& approach: crossing)
        claims.add({index, approach.road, vehicle.secondsGivingWay});
}

void Junctions::plan(Fleet& fleet,
                     VehicleIndex index,
                     const std::optional<Leader>& leader,
                     MotionPlan& plan)
{
    auto& vehicle = fleet[index];
    auto crossing = nextCrossing(vehicle);

    if (crossing.empty())
        return;

    auto clearance = crossing.front().clearance;
    auto isRed = isStoppedBySignal(vehicle, crossing);
    auto isFull =
        wouldStandInCrossing(vehicle, crossing, leader)
        || (clearance < exitCheckDistance && !hasExit(fleet, index, crossing));
    auto occupied = isOccupied(index, crossing);
    auto givesWay = occupied || mustGiveWay(fleet, index, crossing);

    if ((isRed || isFull || givesWay) && clearance > -lineTolerance)
    {
        auto room = std::max(0.0, clearance);
        plan.limitRoom(room);
        plan.limitSpeed(std::sqrt(brakingAtLine * room));

        if (isFull)
            vehicle.secondsGivingWay = 0.0;
        else if (!isRed && isStandingAtLine(vehicle, clearance))
            vehicle.secondsGivingWay += step;

        return;
    }

    auto mayReachLine =
        clearance < std::max(holdDistance, vehicle.speed * step + holdMargin);

    if (mayReachLine && !occupied)
        take(vehicle, index, crossing);
}

void Junctions::take(Vehicle& vehicle, VehicleIndex index, const Crossing& crossing)
{
    for (auto& approach: crossing)
    {
        vehicle.holds.add({.road = approach.road,
                           .releasedAt = vehicle.metresTravelled
                                         + metresToClear(vehicle, approach)});
        holders.add({index, approach.road});
    }

    vehicle.secondsGivingWay = 0.0;
}

double Junctions::metresToClear(const Vehicle& vehicle,
                                const Approach& approach) const
{
    return approach.distanceToEnd + farHalfOf(graph[approach.road])
           + lengthOf(vehicle) * 0.5 - earlyRelease;
}

std::optional<Junctions::Approach>
    Junctions::nextApproach(const Vehicle& vehicle) const
{
    auto place = vehicle.place;
    auto ahead =
        roads.walk(place.road,
                   maxRoadsToJunction - 1,
                   place.distance + maxDistanceToLine + lengthOf(vehicle) * 0.5);

    auto isHeld = [&](const Road& road)
    {
        return std::ranges::any_of(vehicle.holds,
                                   [&](const JunctionHold& hold)
                                   { return graph[hold.road].node == road.node; });
    };

    for (auto [index, start]: ahead)
    {
        auto& road = graph[index];
        auto distanceToEnd = start + road.length - place.distance;
        auto approach = Approach {.road = index,
                                  .distanceToEnd = distanceToEnd,
                                  .clearance = distanceToEnd - road.stopDistance
                                               - lengthOf(vehicle) * 0.5};

        if (approach.clearance >= maxDistanceToLine)
            return {};

        if (road.node && !isHeld(road) && metresToClear(vehicle, approach) > 0.0)
            return approach;
    }

    return {};
}

Junctions::Crossing Junctions::nextCrossing(const Vehicle& vehicle) const
{
    auto approach = nextApproach(vehicle);

    if (!approach)
        return {};

    auto crossing = Crossing {*approach};
    auto room = spaceAfterJunction(graph[approach->road]);
    auto next = roads.successor(approach->road);

    for (auto count = 0; next && count < maxExitRoads; ++count)
    {
        auto& road = graph[*next];
        approach->distanceToEnd += road.length - graph[approach->road].entryDistance;
        approach->road = *next;
        approach->clearance =
            approach->distanceToEnd - road.stopDistance - lengthOf(vehicle) * 0.5;

        if (room + lineOf(road) > shortestQueueSpace)
            break;

        room += road.metresToSuccessor();

        if (road.node)
        {
            crossing.add(*approach);
            room = spaceAfterJunction(road);
        }

        next = roads.successor(*next);
    }

    return crossing;
}

// The speed lags a step behind the braking, so without the step's metres a vehicle
// that has nearly come to rest at the line would go on.
bool Junctions::canStopAt(const Vehicle& vehicle, const Approach& approach) const
{
    auto metres = approach.clearance + vehicle.speed * step;
    return metres >= vehicle.speed * vehicle.speed / hardestExpectedBraking;
}

bool Junctions::isStoppedBySignal(const Vehicle& vehicle,
                                  const Crossing& crossing) const
{
    auto& road = graph[crossing.front().road];
    auto light = lightFor(road.axis, signalPhaseAt(now));

    if (road.hasSignal && light == SignalLight::Red)
        return true;

    if (road.hasSignal && light == SignalLight::Yellow
        && canStopAt(vehicle, crossing.front()))
        return true;

    return meetsRedInside(vehicle, crossing);
}

// Whether it could not pass every line of the crossing before the red.
bool Junctions::meetsRedInside(const Vehicle& vehicle,
                               const Crossing& crossing) const
{
    auto hasSignal = [&](const Approach& approach)
    { return graph[approach.road].hasSignal; };

    auto firstSignal = std::ranges::find_if(crossing, hasSignal);
    auto speed = std::max(slowestCrossingSpeed, vehicle.speed);

    auto isRedBefore = [&](const Approach& approach)
    {
        auto& road = graph[approach.road];

        // Signals of both axes are never green together, so the first one decides.
        if (!road.hasSignal || road.axis != graph[firstSignal->road].axis)
            return false;

        auto metres = approach.clearance - crossing.front().clearance
                      + lengthOf(vehicle) * 0.5;
        auto arrival = now + metres / speed + crossingSpareSeconds;

        return lightFor(road.axis, signalPhaseAt(now)) == SignalLight::Red
               || lightFor(road.axis, signalPhaseAt(arrival)) != SignalLight::Green;
    };

    return std::any_of(crossing.begin() + 1, crossing.end(), isRedBefore);
}

bool Junctions::wouldStandInCrossing(const Vehicle& vehicle,
                                     const Crossing& crossing,
                                     const std::optional<Leader>& leader) const
{
    auto& last = crossing.back();
    auto metresToClear =
        last.distanceToEnd + farHalfOf(graph[last.road]) + lengthOf(vehicle) * 0.5;

    return leader && leader->speed < slowLeaderSpeed && leader->gap < metresToClear;
}

// Whether the vehicle and all that are ahead of it fit between the crossing and the
// next line where they could have to wait.
bool Junctions::hasExit(const Fleet& fleet,
                        VehicleIndex index,
                        const Crossing& crossing) const
{
    auto place = fleet[index].place;
    auto last = crossing.back().road;
    auto used = lengthOf(fleet[index]);
    auto next = std::optional {place.road};

    for (auto isInCrossing = true; next && isInCrossing;)
    {
        for (auto other: fleet.onRoad(*next))
            if (*next != place.road || fleet[other].place.distance > place.distance)
                used += queueSpaceOf(fleet[other]);

        isInCrossing = *next != last;
        next = roads.successor(*next);
    }

    // Those still in the crossing will stand in the road behind it.
    auto isNobodyAhead =
        used <= lengthOf(fleet[index]) && (!next || fleet.onRoad(*next).empty());

    if (!isNobodyAhead)
        used += spaceLeftForOthers(fleet, index, last);

    auto room = spaceAfterJunction(graph[last]);

    for (auto count = 0; next && count < maxExitRoads; ++count)
    {
        auto& road = graph[*next];
        auto line = lineOf(road);
        auto queueEnd = queueEndBeforeMerge(graph, road);

        if (queueEnd && room + *queueEnd > 0.0)
        {
            for (auto other: fleet.onRoad(*next))
                if (other != index
                    && fleet[other].place.distance < *queueEnd + queueEndTolerance)
                    used += queueSpaceOf(fleet[other]);

            // An empty road always has room for one.
            auto length = lengthOf(fleet[index]);
            return used <= length || room + *queueEnd + length * 0.5 >= used;
        }

        for (auto other: fleet.onRoad(*next))
        {
            auto& ahead = fleet[other];
            auto front = ahead.place.distance + lengthOf(ahead) * 0.5;
            auto hasPassedLine = road.node && front >= line + queueLineTolerance;

            if (other != index && !hasPassedLine)
                used += queueSpaceOf(ahead);
        }

        if (road.node)
            return room + line >= used;

        room += road.metresToSuccessor();
        next = roads.successor(*next);
    }

    return !next || room >= used;
}

// The roads whose vehicles cross the road's junction together with their own, because
// there is no space to wait between. Without those that lead through `excluded`.
eacp::Vector<RoadIndex> Junctions::entriesThrough(RoadIndex road,
                                                  RoadIndex excluded) const
{
    auto entries = eacp::Vector<RoadIndex> {};
    auto between = eacp::Vector<RoadIndex> {road};

    auto addEntry = [&](RoadIndex before, RoadIndex after)
    {
        auto space = spaceAfterJunction(graph[before]) + lineOf(graph[after]);

        if (graph[before].node && space <= shortestQueueSpace && before != excluded
            && std::ranges::find(between, before) == between.end())
        {
            entries.add(before);
            between.add(before);
        }
    };

    for (auto count = 0; count < between.size() && count < maxExitRoads; ++count)
    {
        auto after = between[count];

        if (!graph[after].node || after == excluded)
            continue;

        for (auto before: graph[after].predecessors)
            addEntry(before, after);

        for (auto before: graph[after].joiningRoads)
            addEntry(before, after);
    }

    return entries;
}

// Without it the traffic of one street could fill a block on every green, and nobody
// would ever get into it from another. Whoever has stood longest goes first.
double Junctions::spaceLeftForOthers(const Fleet& fleet,
                                     VehicleIndex index,
                                     RoadIndex entry) const
{
    auto next = roads.successor(entry);

    if (!next)
        return 0.0;

    auto isWaiting = [&](const Road& road, const Vehicle& vehicle)
    {
        return vehicle.secondsStanding > fleet[index].secondsStanding
               && vehicle.place.distance > lineOf(road) - farthestWaiting;
    };

    auto metresTakenBy = [](const Road& road)
    { return road.entryDistance + farHalfOf(road); };

    auto isSomeoneWaitingOn = [&](RoadIndex other)
    {
        return graph[other].node
               && std::ranges::any_of(
                   fleet.onRoad(other),
                   [&](VehicleIndex waiting)
                   { return isWaiting(graph[other], fleet[waiting]); });
    };

    auto isSomeoneWaitingBefore = [&](RoadIndex other)
    {
        auto entries = entriesThrough(other, fleet[index].place.road);
        return std::ranges::any_of(entries, isSomeoneWaitingOn);
    };

    auto space = 0.0;

    auto leaveSpaceFor = [&](RoadIndex other)
    {
        auto& road = graph[other];

        if ((other != entry && isSomeoneWaitingOn(other))
            || isSomeoneWaitingBefore(other))
            space = std::max(space,
                             std::min(metresTakenBy(road) + spaceToEnter
                                          - metresTakenBy(graph[entry]),
                                      lineOf(graph[*next]) - spaceKeptByOthers));
    };

    std::ranges::for_each(graph[*next].predecessors, leaveSpaceFor);
    std::ranges::for_each(graph[*next].joiningRoads, leaveSpaceFor);
    return space;
}

bool Junctions::isOccupied(VehicleIndex index, const Crossing& crossing)
{
    return std::ranges::any_of(
        holders,
        [&](const Occupant& holder)
        { return holder.vehicle != index && isInTheWay(holder, crossing); });
}

// Only before it enters: a vehicle in a junction must be free to leave it.
bool Junctions::mustGiveWay(const Fleet& fleet,
                            VehicleIndex index,
                            const Crossing& crossing)
{
    auto& vehicle = fleet[index];

    if (!vehicle.holds.empty() || !canStopAt(vehicle, crossing.front()))
        return false;

    auto hasWaitedLonger = [&](const Occupant& claim)
    {
        return claim.secondsGivingWay > vehicle.secondsGivingWay
               || (claim.secondsGivingWay == vehicle.secondsGivingWay
                   && claim.vehicle < index);
    };

    return std::ranges::any_of(
        claims,
        [&](const Occupant& claim)
        { return hasWaitedLonger(claim) && isInTheWay(claim, crossing); });
}

bool Junctions::isInTheWay(const Occupant& occupant, const Crossing& crossing)
{
    auto& road = graph[occupant.road];

    return std::ranges::any_of(
        crossing,
        [&](const Approach& approach)
        {
            auto& own = graph[approach.road];
            auto isConflict = std::ranges::find(own.conflicts, occupant.road)
                              != own.conflicts.end();

            return isConflict
                   || (own.node == road.node && own.stream != road.stream
                       && !canPassAbreast(approach.road, occupant.road));
        });
}

// Whether two vehicles that go opposite ways have room beside each other.
bool Junctions::canPassAbreast(RoadIndex a, RoadIndex b)
{
    if (graph[a].turn != Turn::None || graph[b].turn != Turn::None)
        return false;

    if (!areOpposite(graph[a].legs.back().direction, graph[b].legs.back().direction))
        return false;

    auto [pair, isNew] = abreastPairs.try_emplace(std::minmax(a, b));

    if (isNew)
        pair->second =
            stayApart(pathThroughJunction(graph, a), pathThroughJunction(graph, b));

    return pair->second;
}
} // namespace blendiny::Traffic
