// Ported from Manhattan's city/crosswalks.js and city/walkers.js, Copyright (c) 2026
// Blendi, under the MIT License. See THIRD_PARTY.md.

#include "StepsAside.h"

#include "CrossingWalkers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Pedestrians
{
namespace
{
constexpr auto stepsPerSecond = 30.0;
constexpr auto stepSeconds = 1.0 / stepsPerSecond;

// Long enough for people who are passing now to have begun with it.
constexpr auto stepsToCatchUp = (std::int64_t) (4.0 * stepsPerSecond);
constexpr auto viewerJump = 20.0;

// Metres from the viewer.
constexpr auto passingRadius = 44.0;
constexpr auto forgettingRadius = 130.0;

// Between the middles of two bodies, and of a body and the player's.
constexpr auto roomBetweenWalkers = 0.626;
constexpr auto roomRoundPlayer = 0.686;
constexpr auto touchingPlayer = 0.43;

constexpr auto furthestAside = 0.895;

// How far apart, and how long before they meet, two walkers begin to step aside, and
// when they are done.
constexpr auto noticeDistance = 6.5;
constexpr auto doneDistance = 2.4;
constexpr auto noticeSeconds = 2.4;
constexpr auto doneSeconds = 0.8;

// Metres along the walker's way, from the player on.
constexpr auto noticePlayer = -5.5;
constexpr auto besidePlayer = -1.5;
constexpr auto leavingPlayer = 0.45;
constexpr auto pastPlayer = 2.1;

// Low enough for the turn of the body to leave the feet in place.
constexpr auto fastestSideways = 0.75;
constexpr auto sidewaysAcceleration = 1.0;
constexpr auto easingPerSecond = 5.0;

// The body turns with the speed, so it must not stop at once. In each step.
constexpr auto speedKeptWhenBlocked = 0.8;
constexpr auto settledMetres = 0.0005;
constexpr auto settledSpeed = 0.02;

// Of the walker's own pace, and its change per second.
constexpr auto catchingUpRate = 1.18;
constexpr auto rateGainedPerSecond = 2.12;

// Those who are slower than this stand still for the others.
constexpr auto waitingRate = 0.9;

constexpr auto noticeWaiting = 1.29;
constexpr auto metresBehindOthers = 0.917;
constexpr auto slowestPace = 0.5;

// Of the car. A walker further than this from its middle does not mind it.
constexpr auto carRadius = 14.0;
constexpr auto furthestRoundCar = 3.28;

// Of someone off the line whose way is blocked.
constexpr auto patienceSeconds = 2.0;

// At which the walk cycle falls back into the route's, too slowly to see.
constexpr auto extraMetresLostPerSecond = 0.02;

using Movement::PlanVector;

PlanVector operator-(PlanVector a, PlanVector b)
{
    return {a.x - b.x, a.z - b.z};
}

PlanVector operator*(PlanVector vector, double scale)
{
    return {vector.x * scale, vector.z * scale};
}

double dot(PlanVector a, PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

PlanVector between(World::PointXZ from, World::PointXZ to)
{
    return {(double) to.x - from.x, (double) to.z - from.z};
}

double lengthOf(PlanVector vector)
{
    return std::hypot(vector.x, vector.z);
}

PlanVector forwardOf(const WalkerPose& pose)
{
    return {std::sin(pose.heading), std::cos(pose.heading)};
}

PlanVector leftOfForward(PlanVector forward)
{
    return {forward.z, -forward.x};
}

PlanVector velocityOf(const WalkerPose& pose)
{
    return forwardOf(pose) * pose.pace;
}

// Nearer to 0 by `change`.
double eased(double value, double change)
{
    return std::copysign(std::max(0.0, std::abs(value) - change), value);
}

// From 0 at `start` to 1 at `end`, which may be the smaller one.
double smooth(double start, double end, double value)
{
    auto share = std::clamp((value - start) / (end - start), 0.0, 1.0);
    return share * share * (3.0 - 2.0 * share);
}

// How far off the line somebody is who passes the car `offset` metres beside it. Its
// near and far ends are that many metres ahead.
double offsetBesideCar(double offset, double metresToStart, double metresToEnd)
{
    auto metres = std::abs(offset);
    auto leaving = 1.41 + 2.91 * metres;
    auto back = -0.56 - 2.75 * metres;

    return offset * smooth(leaving, 0.33, metresToStart)
           * smooth(back, -0.18, metresToEnd);
}
} // namespace

struct StepsAside::Neighbour
{
    Neighbour(const PosedWalker& walkerToUse, double secondsToUse)
        : walker(walkerToUse)
        , seconds(secondsToUse)
    {
    }

    // Someone at a crossing, who has no room to either side. The seconds are since the
    // last step of the crossings.
    Neighbour(const CrossingWalker& walkerToUse,
              const CrossingPath& pathToUse,
              double secondsToUse)
        : walker({.pose = poseOnPath(walkerToUse, pathToUse, secondsToUse)})
        , seconds(secondsToUse)
        , crossingWalker(&walkerToUse)
        , path(&pathToUse)
        , rooms {0.0, 0.0}
    {
    }

    bool isOnRoute() const { return crossingWalker == nullptr; }

    PlanVector velocityAt(const WalkerPose& pose) const
    {
        return velocityOf(pose) * pass.clock.rate;
    }

    PosedWalker walker;

    // By the walker's own clock.
    double seconds = 0.0;

    Pass pass;

    // Null for the walkers on routes.
    const CrossingWalker* crossingWalker = nullptr;
    const CrossingPath* path = nullptr;

    // Where the walker wants to be, in metres to the left of the line.
    double aim = 0.0;

    // Of the line, to the right and to the left, once it has been looked for.
    std::array<std::optional<double>, 2> rooms;
};

struct StepsAside::Encounter
{
    // How far apart they pass, across their way.
    double miss() const
    {
        return direction * (apartOnLines + useOfA * a->aim + useOfB * b->aim);
    }

    Neighbour* a = nullptr;
    Neighbour* b = nullptr;

    // Metres further apart for each that a or b steps to the left, from -1 to 1.
    double useOfA = 0.0;
    double useOfB = 0.0;

    // From b's line to a's.
    double apartOnLines = 0.0;

    // 1 when a passes on the side that `across` points to, or else -1.
    double direction = 1.0;

    double wantedMiss = 0.0;
};

StepsAside::StepsAside(const SidewalkRoutes& routesToUse,
                       const Movement::CollisionWorld& world)
    : routes(&routesToUse)
    , room(world)
{
}

bool StepsAside::Offset::isZero() const
{
    return side == 0.0 && speed == 0.0 && extraMetres == 0.0;
}

void StepsAside::Offset::ease(double target)
{
    auto left = target - side;

    if (std::abs(left) < settledMetres && std::abs(speed) < settledSpeed)
    {
        side = target;
        speed = 0.0;
        return;
    }

    auto fastest = std::min({std::abs(left) * easingPerSecond,
                             std::sqrt(sidewaysAcceleration * std::abs(left)),
                             fastestSideways});
    auto change = sidewaysAcceleration * stepSeconds;

    speed += std::clamp(std::copysign(fastest, left) - speed, -change, change);
    side += speed * stepSeconds;
}

bool StepsAside::Clock::isOnTime() const
{
    return secondsLate == 0.0 && rate == 1.0 && strideWeight == 1.0;
}

bool StepsAside::Pass::isOver() const
{
    return before.isZero() && now.isZero() && clockBefore.isOnTime()
           && clock.isOnTime() && sideOfPlayer == 0.0 && nextLook == 0.0
           && metresLeft == std::numeric_limits<double>::infinity();
}

void StepsAside::Pass::advanceClock()
{
    constexpr auto metresKept = 0.041;
    constexpr auto metresToStandAt = 0.056;
    constexpr auto speedSquaredPerMetre = 3.44;
    constexpr auto standingPace = 0.134;
    constexpr auto paceOfFullStride = 0.7;
    constexpr auto strideWeightPerSecond = 3.5;

    clockBefore = clock;

    auto wanted = clock.secondsLate > 0.0 ? catchingUpRate : 1.0;
    auto braked =
        std::sqrt(speedSquaredPerMetre * std::max(0.0, metresLeft - metresToStandAt))
        / pace;
    auto furthest = std::max(0.0, metresLeft - metresKept) / pace / stepSeconds;
    auto rate = std::min(
        {wanted, clock.rate + rateGainedPerSecond * stepSeconds, braked, furthest});

    // Nobody gets ahead of the city's clock.
    clock.rate = std::min(rate, 1.0 + clock.secondsLate / stepSeconds);
    clock.secondsLate =
        std::max(0.0, clock.secondsLate + (1.0 - clock.rate) * stepSeconds);

    auto change = strideWeightPerSecond * stepSeconds;
    auto weight = clock.rate < 1.0
                      ? smooth(standingPace, paceOfFullStride, clock.rate * pace)
                      : 1.0;
    clock.strideWeight += std::clamp(weight - clock.strideWeight, -change, change);
}

void StepsAside::update(const Viewer& viewer,
                        double citySeconds,
                        const CrossingWalkers* crossingWalkers,
                        const CarInTheWay* playerCar)
{
    static_assert(CrossingWalkers::stepSeconds == stepSeconds);

    auto steps = citySeconds * stepsPerSecond;
    auto newStep = (std::int64_t) std::ceil(steps);
    auto hasJumped =
        !lastViewer
        || lengthOf(between(lastViewer->position, viewer.position)) > viewerJump
        || newStep < step || newStep > step + stepsToCatchUp;

    lastViewer = viewer;
    lastSeconds = citySeconds;
    car = playerCar != nullptr && playerCar->isOnSidewalk() ? playerCar : nullptr;
    room.setCar(car);

    if (hasJumped)
        startAgain(newStep);

    while (step < newStep)
        takeStep(crossingWalkers, newStep);

    car = nullptr;

    stepShare = 1.0 - ((double) step - steps);
}

void StepsAside::startAgain(std::int64_t lastStep)
{
    passes.clear();
    step = lastStep - stepsToCatchUp;
}

void StepsAside::takeStep(const CrossingWalkers* crossingWalkers,
                          std::int64_t lastStep)
{
    ++step;

    auto seconds = (double) step * stepSeconds;
    auto neighbours = findNeighbours(seconds);

    for (auto& neighbour: neighbours)
    {
        aimRoundPlayer(neighbour);
        aimRoundCar(neighbour, seconds);
    }

    if (crossingWalkers != nullptr)
        crossingWalkers->forEachWalker(
            [&](const CrossingWalker& walker, const CrossingPath& path)
            {
                neighbours.add(Neighbour {
                    walker, path, (double) (step - lastStep) * stepSeconds});
            });

    aimRoundEachOther(neighbours);

    for (auto& neighbour: neighbours)
        if (neighbour.isOnRoute())
            stepSideways(neighbour, seconds);

    lookAhead(neighbours);

    for (auto& neighbour: neighbours)
        if (neighbour.isOnRoute() && !neighbour.pass.isOver())
            passes.emplace(neighbour.walker.walker, neighbour.pass);
}

void StepsAside::stepSideways(Neighbour& neighbour, double citySeconds) const
{
    auto& pose = neighbour.walker.pose;
    auto& pass = neighbour.pass;
    pass.before = pass.now;
    pass.now.ease(neighbour.aim);

    if (room.fits(pose, pass.now.side))
        pass.secondsStuck = 0.0;
    else if (pass.isRoundCar)
        waitOffLine(neighbour, citySeconds);
    else
    {
        pass.now.side = room.fits(pose, pass.before.side)
                            ? pass.before.side
                            : room.fitted(pose, pass.now.side);
        pass.now.speed *= speedKeptWhenBlocked;
    }

    if (pass.isRoundCar || pass.clock.secondsLate > 0.0)
        slowDownInBends(neighbour, citySeconds);

    if (pass.now.side == 0.0 && pass.nextLook == 0.0)
        pass.isRoundCar = false;

    pass.now.extraMetres =
        eased(pass.now.extraMetres
                  + extraMetresOfStep(neighbour, pass.now.side, pass.now.speed),
              extraMetresLostPerSecond * stepSeconds);
}

// Goes no further along the line, so that nobody has to jump back to it.
void StepsAside::waitOffLine(Neighbour& neighbour, double citySeconds) const
{
    auto& pose = neighbour.walker.pose;
    auto& pass = neighbour.pass;
    pass.secondsStuck += stepSeconds;

    auto isAtCar = [&]
    {
        return car != nullptr
               && car->isInTheWayAt(besideWalker(pose, pass.now.side));
    };

    // Squeezes past anything else in the end.
    if (pass.secondsStuck > patienceSeconds && !isAtCar())
        return;

    pass.clock.secondsLate = pass.clockBefore.secondsLate + stepSeconds;
    pass.clock.rate = 0.0;
    neighbour.seconds = citySeconds - pass.clock.secondsLate;
    pose = routes->poseAt(neighbour.walker.walker, neighbour.seconds).value_or(pose);

    if (!room.fits(pose, pass.now.side))
    {
        pass.now.side = pass.before.side;
        pass.now.speed *= speedKeptWhenBlocked;
    }
}

// Off the line, the outside of a bend is longer than the line. Nobody hurries there to
// catch up.
void StepsAside::slowDownInBends(Neighbour& neighbour, double citySeconds) const
{
    constexpr auto furthest = 2.2 * stepSeconds;

    auto& pose = neighbour.walker.pose;
    auto& pass = neighbour.pass;
    auto walker = neighbour.walker.walker;
    auto before = routes->poseAt(
        walker, citySeconds - stepSeconds - pass.clockBefore.secondsLate);

    if (!before)
        return;

    auto metres = lengthOf(between(besideWalker(*before, pass.before.side),
                                   besideWalker(pose, pass.now.side)));

    if (metres <= furthest)
        return;

    pass.clock.rate *= furthest / metres;
    pass.clock.secondsLate =
        pass.clockBefore.secondsLate + (1.0 - pass.clock.rate) * stepSeconds;
    neighbour.seconds = citySeconds - pass.clock.secondsLate;
    pose = routes->poseAt(walker, neighbour.seconds).value_or(pose);
}

void StepsAside::lookAhead(eacp::Vector<Neighbour>& neighbours) const
{
    constexpr auto nearestAhead = 0.12;
    constexpr auto furthestBeside = 0.447;
    constexpr auto sameWayCosine = 0.35;

    auto waiting = eacp::Vector<const Neighbour*> {};

    for (auto& neighbour: neighbours)
        if (neighbour.isOnRoute() && neighbour.pass.clock.rate < waitingRate)
            waiting.add(&neighbour);

    auto placeOf = [](const Neighbour& neighbour)
    { return besideWalker(neighbour.walker.pose, neighbour.pass.now.side); };

    for (auto& neighbour: neighbours)
    {
        if (!neighbour.isOnRoute())
            continue;

        auto& pose = neighbour.walker.pose;
        auto place = placeOf(neighbour);
        auto forward = forwardOf(pose);
        auto left = std::numeric_limits<double>::infinity();

        if (car != nullptr)
            left = car->metresAhead(place, pose.heading).value_or(left);

        for (auto* other: waiting)
        {
            auto apart = between(place, placeOf(*other));
            auto ahead = dot(apart, forward);

            if (ahead > nearestAhead
                && std::abs(dot(apart, leftOfForward(forward))) < furthestBeside
                && dot(forward, forwardOf(other->walker.pose)) > sameWayCosine)
                left = std::min(left, std::max(0.0, ahead - metresBehindOthers));
        }

        neighbour.pass.pace = std::max(slowestPace, pose.pace);
        neighbour.pass.metresLeft =
            left < noticeWaiting ? left : std::numeric_limits<double>::infinity();
    }
}

double StepsAside::extraMetresOfStep(const Neighbour& neighbour,
                                     double side,
                                     double speed) const
{
    if (side == 0.0 && speed == 0.0)
        return 0.0;

    auto& pose = neighbour.walker.pose;
    auto rate = neighbour.pass.clock.rate;
    auto pace = pose.pace * rate;
    auto sideways = (std::hypot(pace, speed) - pace) * stepSeconds;
    auto before = routes->poseAt(neighbour.walker.walker,
                                 neighbour.seconds - stepSeconds * rate);

    if (!before)
        return sideways;

    // The inside of a bend is shorter than the line.
    auto turnToTheLeft =
        std::remainder(pose.heading - before->heading, 2.0 * std::numbers::pi);
    return sideways - side * turnToTheLeft;
}

eacp::Vector<StepsAside::Neighbour> StepsAside::findNeighbours(double seconds)
{
    auto found = eacp::Vector<Neighbour> {};
    auto unfinished = std::exchange(passes, {});

    auto addKnown = [&](RouteWalker walker, Pass pass)
    {
        pass.advanceClock();
        auto ownSeconds = seconds - pass.clock.secondsLate;

        if (auto pose = routes->poseAt(walker, ownSeconds))
            found.add(Neighbour {{walker, *pose}, ownSeconds}).pass = pass;
        else if (pass.clock.secondsLate > 0.0)
            passes.emplace(walker, pass);
    };

    auto add = [&](const PosedWalker& walker)
    {
        if (auto known = unfinished.extract(walker.walker))
            addKnown(walker.walker, known.mapped());
        else
            found.add(Neighbour {walker, seconds});
    };

    auto isKnown = [&](RouteWalker walker)
    {
        return passes.contains(walker)
               || std::ranges::any_of(found,
                                      [&](const Neighbour& neighbour)
                                      { return neighbour.walker.walker == walker; });
    };

    for (auto& walker:
         routes->walkersNear(lastViewer->position, passingRadius, seconds))
        add(walker);

    if (car != nullptr
        && lengthOf(between(lastViewer->position, car->position()))
               > passingRadius - carRadius)
        for (auto& walker: routes->walkersNear(car->position(), carRadius, seconds))
            if (!isKnown(walker.walker))
                add(walker);

    for (auto& [walker, pass]: unfinished)
        if (!isOutOfSight(walker, seconds)
            || (pass.clock.secondsLate > 0.0
                && !isOutOfSight(walker, seconds - pass.clock.secondsLate)))
            addKnown(walker, pass);

    return found;
}

bool StepsAside::isOutOfSight(RouteWalker walker, double seconds) const
{
    auto pose = routes->poseAt(walker, seconds);
    return !pose
           || lengthOf(between(lastViewer->position, pose->position))
                  > forgettingRadius;
}

void StepsAside::aimRoundCar(Neighbour& neighbour, double citySeconds) const
{
    constexpr auto leastOverlap = 0.018;
    constexpr auto undecidedMetres = 0.074;
    constexpr auto decidedSide = 0.13;
    constexpr auto furthestToTurnRound = 0.17;
    constexpr auto secondsOfForesight = 0.25;
    constexpr auto secondsToLookAgain = 3.7;
    constexpr auto secondsToRetry = 0.84;
    constexpr auto secondsWhileMoving = 0.5;

    auto& pose = neighbour.walker.pose;
    auto& pass = neighbour.pass;
    auto outline = car != nullptr ? car->outlineFrom(pose.position, pose.heading)
                                  : std::optional<CarInTheWay::Outline> {};

    auto isInTheWay = [&]
    {
        auto nearer = std::min(outline->left, -outline->right);
        auto further = std::max(outline->left, -outline->right);
        auto reach = further <= furthestRoundCar ? further : nearer;

        return nearer > leastOverlap
               && offsetBesideCar(reach, outline->start, outline->end) != 0.0;
    };

    if (!outline || !isInTheWay())
    {
        pass.sideOfCar = 0.0;
        pass.nextLook = 0.0;
        return;
    }

    auto offsetOn = [&](double side)
    { return side > 0.0 ? outline->left : outline->right; };

    if (citySeconds >= pass.nextLook)
    {
        auto middle = (outline->left + outline->right) / 2.0;
        auto ownSide = neighbour.walker.walker.walker % 2 == 1 ? 1.0 : -1.0;
        auto nearerSide = std::abs(middle) < undecidedMetres
                              ? ownSide
                              : -std::copysign(1.0, middle);
        auto side = std::abs(pass.now.side) > decidedSide
                        ? std::copysign(1.0, pass.now.side)
                        : nearerSide;
        auto canTurnRound = std::abs(pass.now.side) < furthestToTurnRound;

        if (isWayRoundCar(neighbour, *outline, offsetOn(side)))
            pass.sideOfCar = side;
        else if (canTurnRound && isWayRoundCar(neighbour, *outline, offsetOn(-side)))
            pass.sideOfCar = -side;
        else
            pass.sideOfCar = 0.0;

        auto pause = pass.sideOfCar == 0.0 ? secondsToRetry : secondsToLookAgain;
        pass.nextLook = citySeconds + (car->isMoving() ? secondsWhileMoving : pause);
    }

    pass.isRoundCar = true;

    if (pass.sideOfCar != 0.0)
    {
        auto soon = pose.pace * secondsOfForesight;
        neighbour.aim = offsetBesideCar(
            offsetOn(pass.sideOfCar), outline->start - soon, outline->end - soon);
    }
    else if (outline->end > 0.0)
        neighbour.aim = pass.now.side;
}

bool StepsAside::isWayRoundCar(const Neighbour& neighbour,
                               const CarInTheWay::Outline& outline,
                               double offset) const
{
    constexpr auto metresBetweenLooks = 0.459;
    constexpr auto leastOffset = 0.044;

    if (std::abs(offset) > furthestRoundCar)
        return false;

    auto pace = std::max(slowestPace, neighbour.walker.pose.pace);
    auto hasBegun = false;

    for (auto metres = 0.0;; metres += metresBetweenLooks)
    {
        auto side =
            offsetBesideCar(offset, outline.start - metres, outline.end - metres);

        if (std::abs(side) < leastOffset)
        {
            if (hasBegun || metres > outline.end)
                return true;

            continue;
        }

        hasBegun = true;
        auto pose = routes->poseAt(neighbour.walker.walker,
                                   neighbour.seconds + metres / pace);

        if (!pose || !room.fits(*pose, side))
            return false;
    }
}

double StepsAside::roomOutwards(const Neighbour& neighbour, double direction) const
{
    constexpr auto metresBetweenLooks = 0.1;

    auto metres = direction * neighbour.aim;
    auto furthest = metres + furthestAside;

    while (metres < furthest
           && room.fits(neighbour.walker.pose,
                        direction * (metres + metresBetweenLooks)))
        metres += metresBetweenLooks;

    return metres;
}

std::optional<WalkerPose> StepsAside::poseAfter(const Neighbour& neighbour,
                                                double seconds) const
{
    auto when = neighbour.seconds + seconds * neighbour.pass.clock.rate;

    if (neighbour.isOnRoute())
        return routes->poseAt(neighbour.walker.walker, when);

    return poseOnPath(*neighbour.crossingWalker, *neighbour.path, when);
}

double StepsAside::roomAhead(Neighbour& neighbour, double direction) const
{
    constexpr auto numLooks = 10;
    constexpr auto secondsBetweenLooks = 0.2;

    // Metres that a walker can come back in the seconds before a narrow place,
    // over the square of the seconds.
    constexpr auto comingBack = sidewaysAcceleration * 0.13;
    auto& known = neighbour.rooms[direction > 0.0 ? 1 : 0];

    if (known)
        return *known;

    if (neighbour.pass.isRoundCar)
    {
        known = roomOutwards(neighbour, direction);
        return *known;
    }

    auto least = furthestAside;

    for (auto look = 0; look < numLooks; ++look)
    {
        auto ahead = look * secondsBetweenLooks;
        auto spare = comingBack * ahead * ahead;

        if (spare >= least)
            break;

        if (auto pose =
                routes->poseAt(neighbour.walker.walker, neighbour.seconds + ahead))
            least = spare + room.metresBeside(*pose, direction, least - spare);
    }

    known = least;
    return least;
}

void StepsAside::aimRoundPlayer(Neighbour& neighbour) const
{
    auto& pose = neighbour.walker.pose;
    auto& side = neighbour.pass.sideOfPlayer;
    auto fromPlayer = between(lastViewer->position, pose.position);
    auto along = dot(fromPlayer, forwardOf(pose));

    if (!lastViewer->isOnFoot || along < noticePlayer || along > pastPlayer
        || lengthOf(fromPlayer) > -2.0 * noticePlayer)
    {
        side = 0.0;
        return;
    }

    auto secondsLeft = std::max(-along, 0.0) / std::max(pose.pace, 0.1);
    auto beside =
        routes->poseAt(neighbour.walker.walker, neighbour.seconds + secondsLeft)
            .value_or(pose);
    auto across = dot(between(lastViewer->position, beside.position),
                      leftOfForward(forwardOf(beside)));

    auto wantedOn = [&](double direction)
    { return std::max(0.0, roomRoundPlayer - direction * across); };

    if (side == 0.0)
    {
        if (along > 0.0 || std::abs(across) > roomRoundPlayer)
            return;

        constexpr auto secondsToPass = 0.4;

        auto missingOn = [&](double direction)
        {
            auto wanted = wantedOn(direction);
            auto found = std::min(wanted, furthestAside);

            for (auto later: {-secondsToPass, 0.0, secondsToPass})
                if (auto passing = routes->poseAt(
                        neighbour.walker.walker,
                        neighbour.seconds + std::max(0.0, secondsLeft + later)))
                    found = room.metresBeside(*passing, direction, found);

            return wanted - found;
        };

        auto nearerSide = across < -0.1 ? -1.0 : 1.0;
        auto missing = missingOn(nearerSide);
        auto missingOnOther = missingOn(-nearerSide);

        // Where neither side is wide enough, a sidestep would only lead into others.
        if (std::min(missing, missingOnOther) > roomRoundPlayer - touchingPlayer)
            return;

        side = missing > missingOnOther ? -nearerSide : nearerSide;
    }

    auto nearness = std::min(smooth(noticePlayer, besidePlayer, along),
                             smooth(pastPlayer, leavingPlayer, along));
    auto wanted = wantedOn(side) * nearness;

    if (wanted > 0.0)
        neighbour.aim = side * std::min(wanted, roomAhead(neighbour, side));
}

std::optional<StepsAside::Encounter> StepsAside::encounterOf(Neighbour& a,
                                                             Neighbour& b) const
{
    constexpr auto slowestToPass = 0.24;
    constexpr auto leastTurn = 0.076;
    constexpr auto undecidedMiss = 0.1;

    // Their ways bend, so that where they meet is only found step by step.
    constexpr auto numGuesses = 3;

    if (!a.isOnRoute() && !b.isOnRoute())
        return {};

    auto distance =
        lengthOf(between(b.walker.pose.position, a.walker.pose.position));

    if (distance > noticeDistance)
        return {};

    auto poseA = a.walker.pose;
    auto poseB = b.walker.pose;
    auto secondsLeft = 0.0;

    for (auto guess = 0; guess < numGuesses; ++guess)
    {
        auto closing = a.velocityAt(poseA) - b.velocityAt(poseB);
        auto speed = lengthOf(closing);

        if (speed <= slowestToPass)
            break;

        auto behind = dot(between(poseB.position, poseA.position), closing);
        auto better =
            std::clamp(secondsLeft - behind / (speed * speed), 0.0, noticeSeconds);
        auto laterA = poseAfter(a, better);
        auto laterB = poseAfter(b, better);

        if (!laterA || !laterB)
            break;

        secondsLeft = better;
        poseA = *laterA;
        poseB = *laterB;
    }

    auto apart = between(poseB.position, poseA.position);
    auto closing = a.velocityAt(poseA) - b.velocityAt(poseB);
    auto speed = lengthOf(closing);
    auto along = speed > slowestToPass ? closing * (1.0 / speed) : forwardOf(poseA);
    auto across = PlanVector {along.z, -along.x};
    auto metresAlong = dot(apart, along);
    auto squaredRoom =
        roomBetweenWalkers * roomBetweenWalkers - metresAlong * metresAlong;

    if (squaredRoom <= 0.0)
        return {};

    auto encounter =
        Encounter {.a = &a,
                   .b = &b,
                   .useOfA = dot(across, leftOfForward(forwardOf(poseA))),
                   .useOfB = -dot(across, leftOfForward(forwardOf(poseB))),
                   .apartOnLines = dot(across, apart)};

    auto sideNow =
        encounter.useOfA * a.pass.now.side + encounter.useOfB * b.pass.now.side;
    auto decidedBy = std::abs(sideNow) > leastTurn
                             && std::abs(encounter.apartOnLines) < undecidedMiss
                         ? sideNow
                         : encounter.apartOnLines + 0.022;
    encounter.direction = decidedBy < 0.0 ? -1.0 : 1.0;

    auto wanted = std::sqrt(squaredRoom);
    auto miss = encounter.direction * encounter.apartOnLines;

    // Others can push them this much together.
    if (miss > wanted + 2.0 * furthestAside)
        return {};

    miss = std::min(miss, wanted);
    auto urgency = smooth(noticeSeconds, doneSeconds, secondsLeft)
                   * smooth(noticeDistance, doneDistance, distance);

    encounter.wantedMiss = miss + (wanted - miss) * urgency;
    return encounter;
}

void StepsAside::aimRoundEachOther(eacp::Vector<Neighbour>& neighbours) const
{
    // More than one, because someone between two others is pushed by both.
    constexpr auto numRounds = 3;

    // How much of a sidestep must count for someone to make it.
    constexpr auto leastUse = 0.35;

    auto encounters = eacp::Vector<Encounter> {};

    for (auto a = 0; a < neighbours.size(); ++a)
        for (auto b = a + 1; b < neighbours.size(); ++b)
            if (auto encounter = encounterOf(neighbours[a], neighbours[b]))
                encounters.add(*encounter);

    // Returns the metres of `missing` that the walker's sidestep makes up for. `use`
    // is what a metre to the left makes up for.
    auto stepAside = [&](Neighbour& walker, double use, double missing)
    {
        if (std::abs(use) < leastUse || missing <= 0.0)
            return 0.0;

        auto direction = use < 0.0 ? -1.0 : 1.0;

        if (direction == -walker.pass.sideOfPlayer
            || direction == -walker.pass.sideOfCar)
            return 0.0;

        auto free = roomAhead(walker, direction) - direction * walker.aim;
        auto metres = std::clamp(missing / std::abs(use), 0.0, std::max(free, 0.0));
        walker.aim += direction * metres;
        return metres * std::abs(use);
    };

    for (auto round = 0; round < numRounds; ++round)
        for (auto& encounter: encounters)
        {
            auto missing = encounter.wantedMiss - encounter.miss();

            if (missing <= 0.0)
                continue;

            auto useOfA = encounter.direction * encounter.useOfA;
            auto useOfB = encounter.direction * encounter.useOfB;

            missing -= stepAside(*encounter.a, useOfA, missing * 0.5)
                       + stepAside(*encounter.b, useOfB, missing * 0.5);
            missing -= stepAside(*encounter.a, useOfA, missing);
            stepAside(*encounter.b, useOfB, missing);
        }
}

PosedWalker StepsAside::apply(PosedWalker walker) const
{
    return shown(walker).value_or(walker);
}

eacp::Vector<PosedWalker> StepsAside::walkersNear(World::PointXZ centre,
                                                  double radius) const
{
    auto found = eacp::Vector<PosedWalker> {};

    for (auto& onTime: routes->walkersNear(centre, radius, lastSeconds))
        if (auto walker = shown(onTime))
            found.add(*walker);

    for (auto& [walker, pass]: passes)
    {
        if (pass.clock.secondsLate == 0.0
            || std::ranges::find(found, walker, &PosedWalker::walker) != found.end())
            continue;

        auto late = shown({.walker = walker, .pose = {}});

        if (late && lengthOf(between(centre, late->pose.position)) <= radius)
            found.add(*late);
    }

    return found;
}

// Nothing while the walker is in a hole of the route.
std::optional<PosedWalker> StepsAside::shown(const PosedWalker& onTime) const
{
    auto found = passes.find(onTime.walker);

    if (found == passes.end())
        return onTime;

    auto& pass = found->second;
    auto secondsLate =
        std::lerp(pass.clockBefore.secondsLate, pass.clock.secondsLate, stepShare);

    if (secondsLate == 0.0)
        return offLine(onTime, pass);

    auto pose = routes->poseAt(onTime.walker, lastSeconds - secondsLate);

    if (!pose)
        return {};

    return offLine({onTime.walker, *pose}, pass);
}

PosedWalker StepsAside::offLine(PosedWalker walker, const Pass& pass) const
{
    // Those who stand still take their sidesteps without turning all the way.
    constexpr auto leastRateToTurn = 0.5;

    auto& before = pass.before;
    auto& now = pass.now;
    auto& pose = walker.pose;
    auto speed = std::lerp(before.speed, now.speed, stepShare);
    auto rate = std::lerp(pass.clockBefore.rate, pass.clock.rate, stepShare);

    pose.position = besideWalker(pose, std::lerp(before.side, now.side, stepShare));
    pose.heading += std::atan2(speed, pose.pace * std::max(rate, leastRateToTurn));
    pose.metresWalked += std::lerp(before.extraMetres, now.extraMetres, stepShare);
    pose.pace = std::hypot(pose.pace * rate, speed);
    pose.strideWeight =
        std::lerp(pass.clockBefore.strideWeight, pass.clock.strideWeight, stepShare);
    return walker;
}
} // namespace blendiny::Pedestrians
