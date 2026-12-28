// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "CrossingPath.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <tuple>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

constexpr auto waitingPlaceSpacing = 0.83;

// Between two checks for obstacles.
constexpr auto obstacleCheckSpacing = 0.1;

// To the surface of a post, from a walker's middle.
constexpr auto walkingClearance = 0.269;
constexpr auto joiningClearance = 0.36;

PlanVector movedBy(PlanVector point, PlanVector direction, double metres)
{
    return {point.x + direction.x * metres, point.z + direction.z * metres};
}

PlanVector leftOf(PlanVector direction)
{
    return {direction.z, -direction.x};
}

PlanVector opposite(PlanVector direction)
{
    return {-direction.x, -direction.z};
}

double dotOf(PlanVector a, PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

PlanVector offsetBetween(PlanVector from, PlanVector to)
{
    return {to.x - from.x, to.z - from.z};
}

double metresFromTo(PlanVector from, PlanVector to)
{
    return std::hypot(to.x - from.x, to.z - from.z);
}

PlanVector preciseOf(World::PointXZ point)
{
    return {point.x, point.z};
}

// Beside the route, or nothing past its ends and in its holes.
std::optional<PlanVector>
    pointBeside(const SidewalkRoute& route, double distance, double metresLeft)
{
    if (route.isLoop)
        distance -= std::floor(distance / route.length) * route.length;

    if (distance < 0.0 || distance >= route.length)
        return {};

    auto leg = std::ranges::upper_bound(
        route.legs, distance, std::less {}, &RouteLeg::startDistance);

    if (leg == route.legs.begin())
        return {};

    --leg;

    if (distance >= leg->endDistance)
        return {};

    auto direction = preciseOf(leg->direction);
    auto onLeg = movedBy(preciseOf(leg->start),
                         direction,
                         (distance - leg->startDistance) * leg->stretch);
    return movedBy(onLeg, leftOf(direction), metresLeft);
}

std::pair<int, int> squareOf(PlanVector point)
{
    return {(int) std::floor(point.x), (int) std::floor(point.z)};
}

Movement::Posts treeTrunksOf(const eacp::Vector<World::Tile>& tiles)
{
    constexpr auto smallestDiameter = 0.48f;

    auto trunks = eacp::Vector<Movement::Post> {};

    for (auto& tile: tiles)
        for (auto& tree: tile.trees)
        {
            auto surveyed = tree.trunkDiameter.value_or(smallestDiameter);
            trunks.add({.position = preciseOf(tree.position),
                        .radius = std::max(surveyed, smallestDiameter) * 0.5});
        }

    return Movement::Posts {trunks};
}

class PathBuilder
{
public:
    // The point's distance.
    double add(PlanVector point)
    {
        constexpr auto shortestStep = 0.019;

        if (points.empty())
        {
            points.add({point});
            return 0.0;
        }

        auto& last = points.back();
        auto step = metresFromTo(last.position, point);

        if (step < shortestStep)
            return last.distance;

        return points.add({point, last.distance + step}).distance;
    }

    eacp::Vector<CrossingPathPoint> points;
};
} // namespace

CrossingPathFinder::CrossingPathFinder(const eacp::Vector<World::Tile>& tiles,
                                       const Movement::CollisionWorld& worldToUse,
                                       const SidewalkRoutes& routesToUse)
    : world(worldToUse)
    , routes(routesToUse)
    , trunks(treeTrunksOf(tiles))
{
    constexpr auto longestPiece = 16.0;

    auto found = eacp::Vector<LegPiece> {};

    for (auto route = 0; route < routes.getRoutes().size(); ++route)
        for (auto index = 0; index < routes[route].legs.size(); ++index)
        {
            auto& leg = routes[route].legs[index];
            auto length = (leg.endDistance - leg.startDistance) * leg.stretch;
            auto count = std::max(1, (int) std::ceil(length / longestPiece));
            auto pieceLength = length / count;

            for (auto piece = 0; piece < count; ++piece)
                found.add({.middle = movedBy(preciseOf(leg.start),
                                             preciseOf(leg.direction),
                                             (piece + 0.5) * pieceLength),
                           .halfLength = pieceLength * 0.5,
                           .route = route,
                           .leg = index});
        }

    pieces = Movement::PlanGrid<LegPiece> {found};
}

CrossingPathResult CrossingPathFinder::pathAcross(const CrosswalkSpan& span,
                                                  bool isForwards) const
{
    constexpr auto lanes = std::array {0.456, 0.755, 1.04};
    constexpr auto insideStripes = 0.245;

    auto direction = isForwards ? span.along : opposite(span.along);
    auto firstReason = std::optional<NoPathReason> {};

    for (auto metresLeft: lanes)
    {
        if (metresLeft > span.halfDepth - insideStripes)
            break;

        auto result = pathBeside(span, direction, metresLeft);

        if (std::holds_alternative<CrossingPath>(result))
            return result;

        if (!firstReason)
            firstReason = std::get<NoPathReason>(result);
    }

    return firstReason.value_or(NoPathReason::RoadInterrupted);
}

void CrossingPathFinder::reserveWaitingPlace(const CrossingPath& path)
{
    auto place = std::ranges::find(
        path.points, path.waitingPoint, &CrossingPathPoint::distance);
    waitingPlaces[squareOf(place->position)].add(place->position);
}

CrossingPathResult CrossingPathFinder::pathBeside(const CrosswalkSpan& span,
                                                  PlanVector direction,
                                                  double metresLeft) const
{
    constexpr auto widestRoad = 26.8;

    auto isForwards = dotOf(direction, span.along) > 0.0;
    auto metresBefore = isForwards ? -span.start : span.end;
    auto metresAfter = isForwards ? span.end : -span.start;
    auto middle = movedBy(span.centre, leftOf(direction), metresLeft);

    auto entry = approachFrom(movedBy(middle, direction, -metresBefore),
                              opposite(direction),
                              -1.0,
                              span.mayLeaveRoutes);

    if (auto* reason = std::get_if<NoPathReason>(&entry))
        return *reason;

    auto exit = approachFrom(movedBy(middle, direction, metresAfter),
                             direction,
                             1.0,
                             span.mayLeaveRoutes);

    if (auto* reason = std::get_if<NoPathReason>(&exit))
        return *reason;

    auto& before = std::get<Approach>(entry);
    auto& after = std::get<Approach>(exit);
    auto road = metresFromTo(before.kerb, after.kerb);

    if (road > widestRoad)
        return NoPathReason::RoadTooWide;

    if (auto reason = obstacleOnRoad(before.kerb, direction, road))
        return *reason;

    auto path = CrossingPath {.direction = direction};
    auto builder = PathBuilder {};

    for (auto index = before.points.size() - 1; index >= 0; --index)
        path.waitingPoint = builder.add(before.points[index]);

    path.nearKerb = builder.add(before.kerb);
    path.farKerb = builder.add(after.kerb);
    path.farWaitingPoint = builder.add(after.points.front());

    for (auto point: after.points)
        builder.add(point);

    path.points = std::move(builder.points);
    return path;
}

CrossingPathFinder::ApproachResult CrossingPathFinder::approachFrom(
    PlanVector start, PlanVector outwards, double flow, bool mayLeaveRoutes) const
{
    constexpr auto metresBehindKerb = 0.67;
    constexpr auto kerbClearance = 0.285;
    constexpr auto waitingClearance = 0.352;
    constexpr auto pastKerb = 0.02;
    constexpr auto mostRoutesTried = 10;

    auto metres = metresToKerb(start, outwards);

    if (!metres)
        return NoPathReason::NoKerb;

    auto approach = Approach {.kerb = movedBy(start, outwards, *metres)};
    auto waitingPoint = movedBy(approach.kerb, outwards, metresBehindKerb);

    if (isBlockedByPost(approach.kerb, kerbClearance)
        || isBlockedByPost(waitingPoint, waitingClearance))
        return NoPathReason::PostAtKerb;

    if (auto obstacle = obstacleBetween(
            movedBy(approach.kerb, outwards, pastKerb), waitingPoint, kerbClearance))
        return *obstacle;

    if (isWaitingPlaceTaken(waitingPoint))
        return NoPathReason::WaitingPlaceTaken;

    auto tried = std::set<std::pair<RouteIndex, double>> {};
    auto firstReason = std::optional<NoPathReason> {};
    auto numTried = 0;

    for (auto& joint: jointsNear(approach.kerb, outwards))
    {
        if (numTried++ == mostRoutesTried)
            break;

        if (!tried.emplace(joint.route, joint.travel).second)
            continue;

        auto points = pointsAlong(joint, waitingPoint, outwards, flow);

        if (auto* found = std::get_if<eacp::Vector<PlanVector>>(&points))
        {
            approach.points = std::move(*found);
            return approach;
        }

        if (!firstReason)
            firstReason = std::get<NoPathReason>(points);
    }

    if (mayLeaveRoutes)
        approach.points = pointsOverPavement(waitingPoint, outwards, flow);

    if (!approach.points.empty())
        return approach;

    return firstReason.value_or(NoPathReason::NoSidewalkRoute);
}

eacp::Vector<PlanVector> CrossingPathFinder::pointsOverPavement(
    PlanVector waitingPoint, PlanVector outwards, double flow) const
{
    constexpr auto stepLength = 0.805;
    constexpr auto mostSteps = 31;
    constexpr auto fewestPoints = 12;
    constexpr auto metresToTurn = 3.57;
    constexpr auto turns = std::array {0.0, 0.85, 1.571};
    constexpr auto sidesteps = std::array {0.0, -0.31, 0.31, -0.58, 0.58};
    constexpr auto shorterWhenAside = 0.91;
    constexpr auto widestSidestep = 0.53;
    constexpr auto returnPerMetreAside = 0.12;
    constexpr auto costOfSidesteps = 4.0;
    constexpr auto costOfWrongSide = 3.1;

    auto bestScore = 0.0;
    auto best = eacp::Vector<PlanVector> {};

    for (auto side: {-flow, flow})
        for (auto turn: turns)
        {
            auto points = eacp::Vector<PlanVector> {waitingPoint};
            auto metresAside = 0.0;
            auto cost = turn + (side == flow ? costOfWrongSide : 0.0);

            for (auto step = 1; step <= mostSteps; ++step)
            {
                auto part = std::min(1.0, step * stepLength / metresToTurn);
                auto angle = side * turn * part * part * (3.0 - 2.0 * part);
                auto ahead = PlanVector {
                    std::cos(angle) * outwards.x + std::sin(angle) * outwards.z,
                    std::cos(angle) * outwards.z - std::sin(angle) * outwards.x};
                auto hasMoved = false;

                for (auto sidestep: sidesteps)
                {
                    auto aside =
                        std::clamp(sidestep - returnPerMetreAside * metresAside,
                                   -widestSidestep,
                                   widestSidestep);
                    auto metres =
                        stepLength * (sidestep == 0.0 ? 1.0 : shorterWhenAside);
                    auto point = movedBy(
                        movedBy(points.back(), ahead, metres), leftOf(ahead), aside);

                    if (obstacleBetween(points.back(), point, walkingClearance))
                        continue;

                    metresAside += aside;
                    cost += aside * aside * costOfSidesteps;
                    points.add(point);
                    hasMoved = true;
                    break;
                }

                if (!hasMoved)
                    break;
            }

            auto score = points.size() - cost;

            if (points.size() >= fewestPoints && (best.empty() || score > bestScore))
            {
                bestScore = score;
                best = std::move(points);
            }
        }

    return best;
}

std::optional<double> CrossingPathFinder::metresToKerb(PlanVector start,
                                                       PlanVector outwards) const
{
    constexpr auto step = 0.284;
    constexpr auto numSteps = 13;
    constexpr auto narrowestSidewalk = 0.64;
    constexpr auto numHalvings = 4;

    auto isPaved = [&](double metres)
    { return isSidewalk(movedBy(start, outwards, metres)); };

    for (auto index = -1; index < numSteps; ++index)
    {
        auto metres = index * step;

        if (isPaved(metres))
        {
            if (!isPaved(metres + narrowestSidewalk))
                continue;

            auto onRoad = metres - step;
            auto onSidewalk = metres;

            for (auto halving = 0; halving < numHalvings; ++halving)
            {
                auto middle = (onRoad + onSidewalk) * 0.5;
                (isPaved(middle) ? onSidewalk : onRoad) = middle;
            }

            return (onRoad + onSidewalk) * 0.5;
        }

        auto ground =
            world.getGround().levelAt(movedBy(start, outwards, metres).rounded());

        if (ground && ground->level > 0.f)
            return {};
    }

    return {};
}

eacp::Vector<CrossingPathFinder::Joint>
    CrossingPathFinder::jointsNear(PlanVector kerb, PlanVector outwards) const
{
    constexpr auto aimedAhead = 1.774;
    constexpr auto bestAhead = 1.91;
    constexpr auto nearestAhead = 0.67;
    constexpr auto farthestAhead = 4.36;
    constexpr auto farthestAside = 2.61;
    constexpr auto sharpestTurnBack = -0.39;
    constexpr auto shortestRun = 9.1;
    constexpr auto longRun = 30.2;
    constexpr auto shortRunPenalty = 1.3;
    constexpr auto facingBonus = 0.63;

    auto legs = std::set<std::pair<RouteIndex, int>> {};
    pieces.forEachWithin(kerb,
                         std::hypot(farthestAhead, farthestAside),
                         [&](const LegPiece& piece)
                         { legs.emplace(piece.route, piece.leg); });

    auto aim = movedBy(kerb, outwards, aimedAhead);
    auto joints = eacp::Vector<Joint> {};

    for (auto [routeIndex, legIndex]: legs)
    {
        auto& route = routes[routeIndex];
        auto& leg = route.legs[legIndex];
        auto direction = preciseOf(leg.direction);
        auto start = preciseOf(leg.start);

        auto metres =
            std::clamp(dotOf(offsetBetween(start, aim), direction) / leg.stretch,
                       0.0,
                       leg.endDistance - leg.startDistance);
        auto offset =
            offsetBetween(kerb, movedBy(start, direction, metres * leg.stretch));
        auto ahead = dotOf(offset, outwards);
        auto aside = dotOf(offset, leftOf(outwards));

        if (ahead < nearestAhead || ahead > farthestAhead
            || std::abs(aside) > farthestAside)
            continue;

        auto distance = leg.startDistance + metres;

        for (auto travel: {-1.0, 1.0})
        {
            auto facing = travel * dotOf(direction, outwards);
            auto run = travel < 0.0 ? distance : route.length - distance;

            if (facing < sharpestTurnBack || (run < shortestRun && !route.isLoop))
                continue;

            auto isShort = !route.isLoop && run <= longRun;
            auto score = (ahead - bestAhead) * (ahead - bestAhead) + aside * aside
                         - facingBonus * facing + (isShort ? shortRunPenalty : 0.0);
            joints.add({routeIndex, distance, travel, score});
        }
    }

    std::ranges::stable_sort(joints, {}, &Joint::score);
    return joints;
}

CrossingPathFinder::PointsResult
    CrossingPathFinder::pointsAlong(const Joint& joint,
                                    PlanVector waitingPoint,
                                    PlanVector outwards,
                                    double flow) const
{
    constexpr auto metresToFirst = 0.6;
    constexpr auto spacing = 1.0;
    constexpr auto mostPoints = 33;
    constexpr auto fewestPoints = 8;
    constexpr auto metresBesideRoute = 0.37;
    constexpr auto shortestStepAhead = 0.02;
    constexpr auto longestLink = 3.847;

    auto points = eacp::Vector<PlanVector> {waitingPoint};
    auto reason = NoPathReason::SidewalkRouteEnds;

    for (auto index = 0; index < mostPoints; ++index)
    {
        auto distance =
            joint.distance + joint.travel * (metresToFirst + index * spacing);
        auto point = pointBeside(
            routes[joint.route], distance, metresBesideRoute * joint.travel * flow);

        if (!point)
            break;

        auto isFirst = index == 0;
        auto link = offsetBetween(points.back(), *point);

        if (isFirst
            && (dotOf(link, outwards) < shortestStepAhead
                || std::hypot(link.x, link.z) > longestLink))
            break;

        if (auto obstacle =
                obstacleBetween(points.back(),
                                *point,
                                isFirst ? joiningClearance : walkingClearance))
        {
            reason = *obstacle;
            break;
        }

        points.add(*point);
    }

    if (points.size() <= fewestPoints)
        return reason;

    return points;
}

std::optional<NoPathReason>
    CrossingPathFinder::obstacleAt(PlanVector point, double postClearance) const
{
    if (world.getFootprints().contains(point.rounded()))
        return NoPathReason::InsideBuilding;

    if (isBlockedByPost(point, postClearance))
        return NoPathReason::PostInTheWay;

    return {};
}

std::optional<NoPathReason> CrossingPathFinder::obstacleBetween(
    PlanVector from, PlanVector to, double postClearance) const
{
    auto metres = metresFromTo(from, to);
    auto count = std::max(1, (int) std::ceil(metres / obstacleCheckSpacing));

    auto middle =
        PlanVector {std::midpoint(from.x, to.x), std::midpoint(from.z, to.z)};
    auto hasObstacleNear =
        isBlockedByPost(middle, metres * 0.5 + postClearance)
        || !world.getFootprints()
                .buildingsNear(middle.rounded(), (float) metres * 0.5f + 0.01f)
                .empty();

    for (auto index = 0; index <= count; ++index)
    {
        auto part = (double) index / count;
        auto point = PlanVector {std::lerp(from.x, to.x, part),
                                 std::lerp(from.z, to.z, part)};

        if (hasObstacleNear)
            if (auto obstacle = obstacleAt(point, postClearance))
                return obstacle;

        if (!isSidewalk(point))
            return NoPathReason::OffSidewalk;
    }

    return {};
}

std::optional<NoPathReason> CrossingPathFinder::obstacleOnRoad(PlanVector nearKerb,
                                                               PlanVector direction,
                                                               double metres) const
{
    constexpr auto pastNearKerb = 0.23;
    constexpr auto beforeFarKerb = 0.15;

    for (auto passed = pastNearKerb; passed < metres - beforeFarKerb;
         passed += obstacleCheckSpacing)
    {
        auto point = movedBy(nearKerb, direction, passed);
        auto ground = world.getGround().levelAt(point.rounded());

        if (!ground || ground->surface != (int) World::Surface::Asphalt)
            return NoPathReason::RoadInterrupted;

        if (auto obstacle = obstacleAt(point, walkingClearance))
            return obstacle;
    }

    return {};
}

bool CrossingPathFinder::isBlockedByPost(PlanVector point, double clearance) const
{
    return world.getPosts().isWithin(point, clearance)
           || trunks.isWithin(point, clearance);
}

bool CrossingPathFinder::isSidewalk(PlanVector point) const
{
    auto ground = world.getGround().levelAt(point.rounded());
    return ground && ground->surface == (int) World::Surface::Flags;
}

bool CrossingPathFinder::isWaitingPlaceTaken(PlanVector point) const
{
    auto [column, row] = squareOf(point);

    for (auto i: {-1, 0, 1})
        for (auto j: {-1, 0, 1})
        {
            auto square = waitingPlaces.find({column + i, row + j});

            if (square == waitingPlaces.end())
                continue;

            for (auto place: square->second)
                if (metresFromTo(place, point) < waitingPlaceSpacing)
                    return true;
        }

    return false;
}
} // namespace blendiny::Pedestrians
