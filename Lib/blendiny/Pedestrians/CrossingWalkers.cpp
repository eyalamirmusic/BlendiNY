// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "CrossingWalkers.h"

#include "PersonHash.h"
#include "WalkSignal.h"

#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

constexpr auto reach = 67.0;
constexpr auto closingReach = 85.0;

// From the viewer.
constexpr auto farFadeStart = 68.0;
constexpr auto farFadeEnd = 84.0;

constexpr auto standingSpeed = 0.134;
constexpr auto queueSpacing = 0.917;

double smoothstep(double from, double to, double value)
{
    auto part = std::clamp((value - from) / (to - from), 0.0, 1.0);
    return part * part * (3.0 - 2.0 * part);
}

double metresBetween(PlanVector a, PlanVector b)
{
    return std::hypot(b.x - a.x, b.z - a.z);
}

double metresFrom(World::PointXZ viewer, PlanVector point)
{
    return metresBetween({viewer.x, viewer.z}, point);
}

double headingOf(PlanVector direction)
{
    return std::atan2(direction.x, direction.z);
}

// The shorter way round.
double turnBetween(double from, double to)
{
    return std::remainder(to - from, 2.0 * std::numbers::pi);
}

std::uint32_t seedOf(const Crossing& crossing)
{
    auto toMillimetres = [](double metres)
    { return (std::uint32_t) std::llround(metres * 1000.0); };

    return personHash(toMillimetres(crossing.centre.x)
                      ^ (toMillimetres(crossing.centre.z) * 40213u));
}

// 1 along the crossing's direction and -1 against it.
int travelOf(const Crossing& crossing, const CrossingPath& path)
{
    return path.direction.x * crossing.along.x + path.direction.z * crossing.along.z
                   > 0.0
               ? 1
               : -1;
}

std::uint32_t laneHash(const Crossing& crossing, int pathIndex, int perTravel, int n)
{
    auto travel = travelOf(crossing, crossing.paths[pathIndex]);
    return personHash(seedOf(crossing) + (std::uint32_t) (perTravel * travel + n));
}

// Into CrossingPath::points, of the point before.
int legAt(const CrossingPath& path, double distance)
{
    auto after = std::ranges::upper_bound(
        path.points, distance, {}, &CrossingPathPoint::distance);
    return std::clamp(
        (int) (after - path.points.begin()) - 1, 0, path.points.size() - 2);
}

PlanVector positionAt(const CrossingPath& path, double distance)
{
    auto index = legAt(path, distance);
    auto& start = path.points[index];
    auto& end = path.points[index + 1];
    auto part = (distance - start.distance) / (end.distance - start.distance);

    return {std::lerp(start.position.x, end.position.x, part),
            std::lerp(start.position.z, end.position.z, part)};
}

PlanVector directionOfLeg(const CrossingPath& path, int leg)
{
    auto& start = path.points[leg];
    auto& end = path.points[leg + 1];
    auto metres = end.distance - start.distance;

    return {(end.position.x - start.position.x) / metres,
            (end.position.z - start.position.z) / metres};
}

// Turns in good time at every corner.
double headingAt(const CrossingPath& path, double distance)
{
    constexpr auto metresAroundCorner = 0.67;

    auto leg = legAt(path, distance);
    auto direction = directionOfLeg(path, leg);
    auto blended = direction;

    auto blendWith = [&](int neighbour, double metresToCorner)
    {
        auto share = 0.5 * std::max(0.0, 1.0 - metresToCorner / metresAroundCorner);
        auto other = directionOfLeg(path, neighbour);
        blended.x += share * (other.x - direction.x);
        blended.z += share * (other.z - direction.z);
    };

    if (leg > 0)
        blendWith(leg - 1, distance - path.points[leg].distance);

    if (leg + 2 < path.points.size())
        blendWith(leg + 1, path.points[leg + 1].distance - distance);

    return headingOf(blended);
}

double kerbedLevelAt(const CrossingPath& path, double distance)
{
    constexpr auto rampLength = 0.36;

    static const auto roadLevel =
        (double) Shapes::groundLevelOf((int) World::Surface::Asphalt);
    static const auto sidewalkLevel =
        (double) Shapes::groundLevelOf((int) World::Surface::Flags);

    auto metresToRoad = std::max(path.nearKerb - distance, distance - path.farKerb);
    return std::lerp(
        roadLevel, sidewalkLevel, smoothstep(0.0, rampLength, metresToRoad));
}

double opacityOnPath(const CrossingWalker& walker, const CrossingPath& path)
{
    constexpr auto secondsToAppear = 1.32;
    constexpr auto metresToDisappear = 3.2;

    return std::min(
        smoothstep(0.0, secondsToAppear, walker.age),
        smoothstep(0.0, metresToDisappear, path.length() - walker.before.distance));
}

double opacityFrom(World::PointXZ viewer, PlanVector position)
{
    return 1.0 - smoothstep(farFadeStart, farFadeEnd, metresFrom(viewer, position));
}

bool isAnyoneSeen(const ActiveCrossing& crossing, World::PointXZ viewer)
{
    auto isSeen = [&](const CrossingWalker& walker)
    { return metresFrom(viewer, walker.now.position) < farFadeEnd; };

    return std::ranges::any_of(
        crossing.lanes,
        [&](const CrossingLane& lane)
        { return std::ranges::any_of(lane.walkers, isSeen); });
}

bool mustWait(const CrossingWalker& walker,
              const CrossingPath& path,
              double secondsLeft)
{
    constexpr auto spareSeconds = 1.5;

    auto secondsToCross =
        (path.farKerb - path.waitingPoint) / walker.fullSpeed + spareSeconds;

    return walker.now.distance <= path.waitingPoint && secondsLeft <= secondsToCross;
}

bool isBeforeRoad(const CrossingWalker& walker, const CrossingPath& path)
{
    return walker.now.distance <= path.waitingPoint;
}

bool isNearRoad(const CrossingWalker& walker, const CrossingPath& path)
{
    constexpr auto metresToWaitingPoint = 3.14;

    return isBeforeRoad(walker, path)
           && path.waitingPoint - walker.now.distance < metresToWaitingPoint;
}

bool isCrossing(const CrossingWalker& walker, const CrossingPath& path)
{
    return !isBeforeRoad(walker, path) && walker.now.distance < path.farWaitingPoint;
}

bool needsRoad(const CrossingWalker& walker, const CrossingPath& path)
{
    constexpr auto metresToWaitingPoint = 1.47;

    auto isAboutToSetOff =
        isBeforeRoad(walker, path) && !walker.isHeldAtKerb
        && path.waitingPoint - walker.now.distance < metresToWaitingPoint;

    return isAboutToSetOff || isCrossing(walker, path);
}

bool mindsCar(const CrossingWalker& walker,
              const CrossingPath& path,
              const CarInTheWay& car)
{
    constexpr auto metresToWaitingPoint = 0.85;
    auto distance = walker.now.distance;

    return !car.isMoving()
           || (distance > path.waitingPoint - metresToWaitingPoint
               && distance < path.farWaitingPoint);
}

Traffic::CrossingInUse whereCarsStop(const Crossing& crossing)
{
    constexpr auto halfDepth = 1.61;
    constexpr auto metresBehindKerb = 0.743;

    auto middle = (crossing.roadStart + crossing.roadEnd) / 2.0;
    auto centre = PlanVector {crossing.centre.x + crossing.along.x * middle,
                              crossing.centre.z + crossing.along.z * middle};

    return {.centre = centre.rounded(),
            .along = crossing.along.rounded(),
            .halfSpan =
                (crossing.roadEnd - crossing.roadStart) / 2.0 + metresBehindKerb,
            .halfDepth = halfDepth};
}

// Those who are held at the kerb, and those behind others, get no further than this.
double furthestFor(const CrossingWalker& walker,
                   const CrossingPath& path,
                   const CrossingWalker* leader)
{
    constexpr auto secondsBehindLeader = 0.29;

    auto furthest = walker.isHeldAtKerb ? path.waitingPoint
                                        : std::numeric_limits<double>::infinity();

    if (leader != nullptr)
        furthest = std::min(furthest,
                            leader->now.distance - queueSpacing
                                + secondsBehindLeader * leader->now.speed);

    return std::max(furthest, walker.now.distance);
}

void updateStance(CrossingWalker& walker, const CrossingPath& path)
{
    constexpr auto metresOfWaiting = 0.673;
    constexpr auto radiansPerSecond = 4.0;
    constexpr auto strideWeightPerSecond = 3.5;
    constexpr auto speedOfFullStride = 0.7;
    constexpr auto mostTurn = radiansPerSecond * CrossingWalkers::stepSeconds;
    constexpr auto mostWeight = strideWeightPerSecond * CrossingWalkers::stepSeconds;

    auto& now = walker.now;
    auto isStanding = now.speed < standingSpeed;
    auto facesRoad =
        isStanding && now.distance >= path.waitingPoint - metresOfWaiting;
    auto wantedHeading =
        facesRoad ? headingOf(path.direction) : headingAt(path, now.distance);
    auto wantedWeight = smoothstep(standingSpeed, speedOfFullStride, now.speed);

    now.position = positionAt(path, now.distance);
    now.heading +=
        std::clamp(turnBetween(now.heading, wantedHeading), -mostTurn, mostTurn);
    now.strideWeight +=
        std::clamp(wantedWeight - now.strideWeight, -mostWeight, mostWeight);
}

void letStand(CrossingWalker& walker)
{
    walker.now.speed = 0.0;
    walker.now.strideWeight = 0.0;
    walker.before = walker.now;
}

bool hasQueue(const Crossing& crossing, int pathIndex)
{
    constexpr auto shortestApproach = 4.81;

    return crossing.demand.isBusy()
           && crossing.paths[pathIndex].waitingPoint > shortestApproach;
}

int numFollowersAt(const CrossingDemand& demand, std::uint32_t random)
{
    constexpr auto crowdedFrom = 0.88;
    auto hasRoomForMore = demand.mostPerPath > CrossingDemand::usualMostPerPath;

    if (demand.hasSmallCorners)
        return 1;

    if (demand.level > crowdedFrom)
        return hasRoomForMore && random % 5 < 2 ? 3 : 2;

    return random % 7 < 3 ? 2 : 1;
}

// Behind the one before.
double metresToFollower(std::uint32_t random, int follower)
{
    return 1.219
           + (personHash(random + 79u * (std::uint32_t) follower) % 71) * 0.014;
}

double secondsToNext(const CrossingDemand& demand, std::uint32_t random)
{
    if (!demand.isBusy())
        return 14.0 + random % 17;

    return 6.823 + (random % 41) * 0.197 + (1.0 - demand.level) * 11.0;
}

bool isCornerTaken(const CrossingDemand& demand,
                   const CrossingPath& path,
                   const CrossingLane& lane)
{
    constexpr auto metresPastKerb = 1.52;

    // The whole way to the kerb in the original, whose paths are shorter.
    constexpr auto metresToWaitingPoint = 15.15;

    auto isAtCorner = [&](const CrossingWalker& walker)
    {
        auto distance = walker.now.distance;
        return distance > path.waitingPoint - metresToWaitingPoint
               && distance < path.nearKerb + metresPastKerb;
    };

    return demand.isBusy() && demand.hasSmallCorners
           && std::ranges::any_of(lane.walkers, isAtCorner);
}
} // namespace

WalkerPose poseOnPath(const CrossingWalker& walker,
                      const CrossingPath& path,
                      double seconds)
{
    auto& now = walker.now;
    auto end = walker.isHeldAtKerb ? path.waitingPoint : path.length();
    auto distance = std::clamp(now.distance + now.speed * seconds, 0.0, end);
    auto isStanding = distance == end || now.speed < standingSpeed;

    return {.position = positionAt(path, distance).rounded(),
            .heading = isStanding ? now.heading : headingAt(path, distance),
            .distance = distance,
            .pace = isStanding ? 0.0 : now.speed};
}

CrossingWalkers::CrossingWalkers(const Crossings& crossingsToUse,
                                 const World::Terrain& terrainToUse)
    : crossings(&crossingsToUse)
    , terrain(&terrainToUse)
{
}

void CrossingWalkers::update(World::PointXZ viewer,
                             double citySeconds,
                             const Traffic::Traffic* traffic,
                             const CarInTheWay* car)
{
    constexpr auto longestHistory =
        (std::int64_t) (Traffic::signalCycleSeconds / stepSeconds);

    auto steps = citySeconds / stepSeconds;
    auto wholeSteps = (std::int64_t) std::floor(steps);
    auto firstStep = wholeSteps - longestHistory;

    auto startsAnew =
        !stepsDone || *stepsDone > wholeSteps || *stepsDone < firstStep;

    if (startsAnew)
    {
        active.clear();
        stepsDone = firstStep;
        nextRefresh = (double) firstStep * stepSeconds;
    }

    for (; *stepsDone < wholeSteps; ++*stepsDone)
        step(viewer,
             (double) *stepsDone * stepSeconds,
             startsAnew ? nullptr : traffic,
             car);

    if (startsAnew && traffic != nullptr)
        makeWayFor(*traffic);

    collectCrossingsInUse();
    updateAppearances(viewer, steps - (double) wholeSteps);
}

void CrossingWalkers::makeWayFor(const Traffic::Traffic& traffic)
{
    for (auto& activeCrossing: active)
    {
        auto& crossing = (*crossings)[activeCrossing.crossing];

        if (traffic.isClear(whereCarsStop(crossing)))
            continue;

        for (auto index = 0; index < activeCrossing.lanes.size(); ++index)
        {
            auto& path = crossing.paths[index];
            auto& walkers = activeCrossing.lanes[index].walkers;

            walkers.eraseIf([&](const CrossingWalker& walker)
                            { return isCrossing(walker, path); });

            for (auto& walker: walkers)
                walker.isHeldAtKerb = isBeforeRoad(walker, path);
        }
    }
}

void CrossingWalkers::collectCrossingsInUse()
{
    crossingsInUse.clear();

    for (auto& activeCrossing: active)
    {
        auto& crossing = (*crossings)[activeCrossing.crossing];

        auto isInUse = [&](int pathIndex)
        {
            return std::ranges::any_of(
                activeCrossing.lanes[pathIndex].walkers,
                [&](const CrossingWalker& walker)
                { return needsRoad(walker, crossing.paths[pathIndex]); });
        };

        for (auto index = 0; index < activeCrossing.lanes.size(); ++index)
            if (isInUse(index))
            {
                crossingsInUse.add(whereCarsStop(crossing));
                break;
            }
    }
}

std::optional<Traffic::CrossingInUse>
    CrossingWalkers::stripKeptClearFor(std::uint32_t id) const
{
    for (auto& activeCrossing: active)
        for (auto index = 0; index < activeCrossing.lanes.size(); ++index)
            for (auto& walker: activeCrossing.lanes[index].walkers)
            {
                auto& crossing = (*crossings)[activeCrossing.crossing];

                if (walker.id == id && isCrossing(walker, crossing.paths[index]))
                    return whereCarsStop(crossing);
            }

    return {};
}

int CrossingWalkers::walkerCount() const
{
    auto count = 0;

    for (auto& crossing: active)
        for (auto& lane: crossing.lanes)
            count += lane.walkers.size();

    return count;
}

void CrossingWalkers::step(World::PointXZ viewer,
                           double citySeconds,
                           const Traffic::Traffic* traffic,
                           const CarInTheWay* car)
{
    constexpr auto metresToRefresh = 6.0;

    if (citySeconds >= nextRefresh
        || metresFrom(viewer, {refreshedAt.x, refreshedAt.z}) > metresToRefresh)
        refresh(viewer, citySeconds);

    for (auto& activeCrossing: active)
    {
        auto& crossing = (*crossings)[activeCrossing.crossing];

        // So that nobody sets off within a step in which the time runs out.
        auto secondsLeft =
            std::min(secondsLeftToCross(crossing.axis, citySeconds),
                     secondsLeftToCross(crossing.axis, citySeconds + stepSeconds));

        if (!activeCrossing.isClosing)
            welcome(activeCrossing, viewer, citySeconds);

        auto knownToBeClear = std::optional<bool> {};

        auto isClear = [&]
        {
            if (!knownToBeClear)
                knownToBeClear =
                    traffic == nullptr || traffic->isClear(whereCarsStop(crossing));

            return *knownToBeClear;
        };

        for (auto index = 0; index < activeCrossing.lanes.size(); ++index)
            walk(crossing.paths[index],
                 activeCrossing.lanes[index],
                 secondsLeft,
                 car,
                 isClear);
    }
}

void CrossingWalkers::refresh(World::PointXZ viewer, double citySeconds)
{
    constexpr auto secondsBetween = 0.714;
    constexpr auto mostCrossings = 8;

    nextRefresh = citySeconds + secondsBetween;
    refreshedAt = viewer;

    for (auto& crossing: active)
        crossing.isClosing =
            metresFrom(viewer, (*crossings)[crossing.crossing].centre)
            > closingReach;

    std::erase_if(active.getVector(),
                  [&](const ActiveCrossing& crossing)
                  { return crossing.isClosing && !isAnyoneSeen(crossing, viewer); });

    auto numOpen = std::ranges::count(active, false, &ActiveCrossing::isClosing);

    for (auto index: crossings->crossingsNear(viewer, reach))
    {
        if (numOpen >= mostCrossings)
            break;

        if (std::ranges::count(active, index, &ActiveCrossing::crossing) > 0)
            continue;

        open(index, citySeconds);
        ++numOpen;
    }
}

void CrossingWalkers::open(CrossingIndex index, double citySeconds)
{
    constexpr auto secondsToFirstArrival = 4.0;

    auto& crossing = (*crossings)[index];
    auto isGreen = secondsLeftToCross(crossing.axis, citySeconds) > 0.0;
    auto& activeCrossing = active.create();
    activeCrossing.crossing = index;
    auto& lanes = activeCrossing.lanes;
    lanes.resize(crossing.paths.size());

    for (auto pathIndex = 0; pathIndex < lanes.size(); ++pathIndex)
    {
        auto& lane = lanes[pathIndex];
        auto random = laneHash(crossing, pathIndex, 1, 0);
        lane.nextArrival =
            citySeconds + secondsToFirstArrival + (random % 127) * 0.096;

        if (hasQueue(crossing, pathIndex))
            populateBusyLane(crossing, pathIndex, lane, isGreen);
        else
            populateQuietLane(crossing, pathIndex, lane, isGreen);
    }
}

void CrossingWalkers::populateQuietLane(const Crossing& crossing,
                                        int pathIndex,
                                        CrossingLane& lane,
                                        bool isGreen)
{
    auto random = laneHash(crossing, pathIndex, 1, 0);
    auto waitingPoint = crossing.paths[pathIndex].waitingPoint;
    auto metresBefore = isGreen ? 1.0 + (random % 473) * 0.015 : 0.0;
    auto* first =
        add(crossing, pathIndex, lane, waitingPoint - metresBefore, mostWalkers);

    if (first == nullptr || isGreen)
        return;

    letStand(*first);

    if (random % 3 == 0)
        if (auto* second = add(
                crossing, pathIndex, lane, waitingPoint - queueSpacing, mostWalkers))
            letStand(*second);
}

void CrossingWalkers::populateBusyLane(const Crossing& crossing,
                                       int pathIndex,
                                       CrossingLane& lane,
                                       bool isGreen)
{
    constexpr auto nearestToEntrance = 0.52;

    auto random = laneHash(crossing, pathIndex, 1, 0);
    auto metresBefore = isGreen ? 0.262 + (random % 127) * 0.011 : 0.0;
    auto distance = crossing.paths[pathIndex].waitingPoint - metresBefore;
    auto* first = add(crossing, pathIndex, lane, distance, mostWalkersWhenBusy);

    if (first == nullptr)
        return;

    if (!isGreen)
        letStand(*first);

    auto numFollowers = numFollowersAt(crossing.demand, random);

    for (auto index = 0; index < numFollowers; ++index)
    {
        distance -= metresToFollower(random, index);

        if (distance < nearestToEntrance)
            break;

        add(crossing, pathIndex, lane, distance, mostWalkersWhenBusy);
    }
}

void CrossingWalkers::welcome(ActiveCrossing& activeCrossing,
                              World::PointXZ viewer,
                              double citySeconds)
{
    constexpr auto entrance = 0.15;
    constexpr auto metresFromViewer = 2.5;
    constexpr auto secondsToNextTry = 3.37;

    auto& crossing = (*crossings)[activeCrossing.crossing];
    auto mostInTotal = crossing.demand.isBusy() ? mostWalkersWhenBusy : mostWalkers;

    for (auto pathIndex = 0; pathIndex < activeCrossing.lanes.size(); ++pathIndex)
    {
        auto& lane = activeCrossing.lanes[pathIndex];

        auto& path = crossing.paths[pathIndex];

        if (citySeconds <= lane.nextArrival
            || isCornerTaken(crossing.demand, path, lane))
            continue;

        auto random = laneHash(crossing, pathIndex, 9, lane.numArrived);
        auto place = positionAt(path, entrance);
        auto hasCome =
            metresFrom(viewer, place) >= metresFromViewer
            && add(crossing, pathIndex, lane, entrance, mostInTotal) != nullptr;

        lane.nextArrival =
            citySeconds
            + (hasCome ? secondsToNext(crossing.demand, random) : secondsToNextTry);
    }
}

CrossingWalker* CrossingWalkers::add(const Crossing& crossing,
                                     int pathIndex,
                                     CrossingLane& lane,
                                     double distance,
                                     int mostInTotal)
{
    auto& path = crossing.paths[pathIndex];

    if (lane.walkers.size() >= crossing.demand.mostPerPath
        || walkerCount() >= mostInTotal || isAnyoneNear(positionAt(path, distance)))
        return nullptr;

    auto id = laneHash(crossing, pathIndex, 31, 513 * lane.numArrived++);
    auto fullSpeed = 1.22 + 0.0096 * (id % 47);
    auto shape = PersonShape::from(id);

    // Runners do not wait at crossings.
    while (isRunner(shape.outfit))
    {
        id = personHash(id);
        shape = PersonShape::from(id);
    }

    auto state = CrossingWalker::State {.distance = distance,
                                        .position = positionAt(path, distance),
                                        .heading = headingAt(path, distance),
                                        .speed = fullSpeed};

    return &lane.walkers.add({.id = id,
                              .shape = shape,
                              .fullSpeed = fullSpeed,
                              .now = state,
                              .before = state});
}

template <typename IsClear>
void CrossingWalkers::walk(const CrossingPath& path,
                           CrossingLane& lane,
                           double secondsLeft,
                           const CarInTheWay* car,
                           IsClear&& isClear)
{
    constexpr auto acceleration = 2.18;
    constexpr auto braking = 3.0;
    constexpr auto speedSquaredPerMetre = 3.4;

    const CrossingWalker* leader = nullptr;

    for (auto& walker: lane.walkers)
    {
        auto& now = walker.now;
        walker.isHeldAtKerb = mustWait(walker, path, secondsLeft)
                              || (isNearRoad(walker, path) && !isClear());
        auto furthest = furthestFor(walker, path, leader);

        if (car != nullptr && mindsCar(walker, path, *car))
            if (auto metres =
                    car->metresAheadOnCrossing(now.position.rounded(), now.heading))
                furthest = std::min(furthest, now.distance + *metres);

        auto wanted =
            std::min(walker.fullSpeed,
                     std::sqrt(speedSquaredPerMetre * (furthest - now.distance)));

        if (now.distance < path.waitingPoint || now.distance > path.farWaitingPoint)
            wanted = std::min(wanted, speedBehindOthers(walker));

        walker.before = now;
        auto speed = std::clamp(wanted,
                                std::max(0.0, now.speed - braking * stepSeconds),
                                now.speed + acceleration * stepSeconds);
        now.distance = std::min(furthest, now.distance + speed * stepSeconds);
        now.speed = (now.distance - walker.before.distance) / stepSeconds;
        walker.age += stepSeconds;
        updateStance(walker, path);
        leader = &walker;
    }

    std::erase_if(lane.walkers.getVector(),
                  [&](const CrossingWalker& walker)
                  { return walker.before.distance >= path.length(); });
}

double CrossingWalkers::speedBehindOthers(const CrossingWalker& walker) const
{
    constexpr auto farthest = 1.47;
    constexpr auto nearestAhead = 0.12;
    constexpr auto farthestAside = 0.447;
    constexpr auto sameWayCosine = 0.35;
    constexpr auto slowest = 0.485;

    auto& own = walker.now;
    auto x = std::sin(own.heading);
    auto z = std::cos(own.heading);
    auto speed = walker.fullSpeed;

    for (auto& crossing: active)
        for (auto& lane: crossing.lanes)
            for (auto& other: lane.walkers)
            {
                auto dx = other.now.position.x - own.position.x;
                auto dz = other.now.position.z - own.position.z;

                if (std::abs(dx) > farthest || std::abs(dz) > farthest)
                    continue;

                auto ahead = dx * x + dz * z;
                auto aside = std::abs(z * dx - x * dz);

                if (ahead > nearestAhead && aside < farthestAside
                    && std::cos(other.now.heading - own.heading) > sameWayCosine)
                    speed =
                        std::min(speed, std::max(slowest, (ahead - 0.315) * 1.54));
            }

    return speed;
}

bool CrossingWalkers::isAnyoneNear(PlanVector point) const
{
    constexpr auto nearest = 0.864;

    for (auto& crossing: active)
        for (auto& lane: crossing.lanes)
            for (auto& walker: lane.walkers)
                if (metresBetween(walker.now.position, point) < nearest)
                    return true;

    return false;
}

void CrossingWalkers::updateAppearances(World::PointXZ viewer, double partOfStep)
{
    appearances.clear();

    for (auto& crossing: active)
        for (auto index = 0; index < crossing.lanes.size(); ++index)
            for (auto& walker: crossing.lanes[index].walkers)
            {
                auto& path = (*crossings)[crossing.crossing].paths[index];
                auto opacity = std::min(opacityOnPath(walker, path),
                                        opacityFrom(viewer, walker.now.position));

                if (opacity <= 0.0)
                    continue;

                appearances.add(appearanceOf(walker, path, partOfStep)).opacity =
                    (float) opacity;
            }
}

PedestrianAppearance CrossingWalkers::appearanceOf(const CrossingWalker& walker,
                                                   const CrossingPath& path,
                                                   double partOfStep) const
{
    auto& before = walker.before;
    auto& now = walker.now;
    auto between = [&](double from, double to)
    { return std::lerp(from, to, partOfStep); };

    auto distance = between(before.distance, now.distance);
    auto position = positionAt(path, distance).rounded();
    auto turn = turnBetween(before.heading, now.heading) * partOfStep;
    auto strideWeight = between(before.strideWeight, now.strideWeight);

    return {.id = walker.id,
            .position = position,
            .height =
                terrain->heightAt(position) + (float) kerbedLevelAt(path, distance),
            .heading = (float) (before.heading + turn),
            .gait = walker.shape.gaitAfter(distance),
            .pace = (float) between(before.speed, now.speed),
            .strideWeight = (float) strideWeight,
            .isWaiting = strideWeight == 0.0};
}
} // namespace blendiny::Pedestrians
