// Ported from Manhattan's city/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "WalkerMotion.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Pedestrians
{
namespace
{
constexpr auto laneOffset = 0.388;
constexpr auto laneSway = 0.026;
constexpr auto laneSwayRate = 0.63;
static_assert(laneOffset + laneSway == widestLane);

constexpr auto paceSway = 0.3;
constexpr auto paceSwayRate = 0.27;

// From an end of the route to where walkers begin to turn round.
constexpr auto turnLength = 0.86;

// How far before and after the walker the route's direction is averaged.
constexpr auto directionReach = 1.36;

// Keeps walkers at the far end on the last leg.
constexpr auto endMargin = 0.000001;

struct LanePlace
{
    double distance = 0.0;

    // 1 towards the route's end, -1 towards its start.
    double travel = 1.0;

    // Metres to the left of the route's direction.
    double side = 0.0;

    // Radians added to the heading.
    double turn = 0.0;
};

double wrapped(double value, double length)
{
    return value - std::floor(value / length) * length;
}

LanePlace placeOnStream(const SidewalkRoute& route, int stream, double metres)
{
    auto isGoingBack = route.isLoop ? stream == 1 : metres >= route.length;

    if (!isGoingBack)
        return {.distance = metres};

    auto distance = route.streamLength() - metres;
    return {.distance = std::min(distance, route.length - endMargin),
            .travel = -1.0};
}

// Makes the two lanes one path, by a half circle that ends at the route's end.
void turnRoundAtEnds(LanePlace& place, double routeLength)
{
    auto metresToEnd = std::min(place.distance, routeLength - place.distance);

    if (metresToEnd >= turnLength)
        return;

    auto inwards = place.distance < routeLength * 0.5 ? 1.0 : -1.0;
    auto angle = (1.0 - metresToEnd / turnLength) * std::numbers::pi * 0.5;

    place.distance +=
        inwards * (turnLength - laneOffset * std::sin(angle) - metresToEnd);
    place.side *= std::cos(angle);
    place.turn = place.travel * inwards * angle;
}

// The last leg that starts before this distance, or else the first.
int legAround(const SidewalkRoute& route, double distance)
{
    auto after = std::ranges::upper_bound(
        route.legs, distance, std::less {}, &RouteLeg::startDistance);
    return std::max(0, (int) (after - route.legs.begin()) - 1);
}

bool isInHole(const SidewalkRoute& route, double distance)
{
    if (route.legs.empty())
        return true;

    auto& leg = route.legs[legAround(route, distance)];
    return distance < leg.startDistance || distance >= leg.endDistance;
}

// The leg that joins this one, `step` being 1 for the next and -1 for the previous.
std::optional<int> joiningLeg(const SidewalkRoute& route, int leg, int step)
{
    auto numLegs = route.legs.size();
    auto other = leg + step;
    auto isPastEnd = other < 0 || other == numLegs;

    if (isPastEnd && !route.isLoop)
        return {};

    if (isPastEnd)
        other = other < 0 ? numLegs - 1 : 0;

    auto& earlier = route.legs[step > 0 ? leg : other];
    auto& later = route.legs[step > 0 ? other : leg];

    auto isJoined =
        isPastEnd ? earlier.endDistance == route.length && later.startDistance == 0.0
                  : earlier.endDistance == later.startDistance;

    return isJoined ? std::optional {other} : std::nullopt;
}

struct Direction
{
    void add(World::PointXZ direction, double weight)
    {
        x += direction.x * weight;
        z += direction.z * weight;
    }

    double x = 0.0;
    double z = 0.0;
};

void addJoiningLegs(
    Direction& sum, const SidewalkRoute& route, int leg, int step, double metresLeft)
{
    while (metresLeft > 0.0)
    {
        auto next = joiningLeg(route, leg, step);

        if (!next)
            return;

        leg = *next;
        auto& joined = route.legs[leg];
        auto weight =
            std::min(metresLeft, joined.endDistance - joined.startDistance);

        sum.add(joined.direction, weight);
        metresLeft -= weight;
    }
}

Direction directionAt(const SidewalkRoute& route, int leg, double distance)
{
    auto& around = route.legs[leg];
    auto length = around.endDistance - around.startDistance;
    auto before = std::clamp(distance - around.startDistance, 0.0, length);
    auto after = length - before;

    auto sum = Direction {};
    sum.add(around.direction,
            std::min(before, directionReach) + std::min(after, directionReach));
    addJoiningLegs(sum, route, leg, -1, directionReach - before);
    addJoiningLegs(sum, route, leg, 1, directionReach - after);

    auto size = std::hypot(sum.x, sum.z);

    if (size == 0.0)
        return {around.direction.x, around.direction.z};

    return {sum.x / size, sum.z / size};
}
} // namespace

std::optional<WalkerPose> poseOnRoute(const SidewalkRoute& route,
                                      const WalkerIdentity& walker,
                                      double citySeconds)
{
    auto pace = route.speeds[walker.stream];
    auto metresWalked =
        pace * citySeconds
        + paceSway * std::sin(paceSwayRate * citySeconds + walker.delay);

    auto place =
        placeOnStream(route,
                      walker.stream,
                      wrapped(walker.phase + metresWalked, route.streamLength()));

    if (isInHole(route, place.distance))
        return {};

    place.side =
        place.travel
        * ((route.isOneWay ? 0.0 : laneOffset)
           + laneSway * std::sin(laneSwayRate * citySeconds + walker.delay));

    if (!route.isLoop)
        turnRoundAtEnds(place, route.length);

    auto legIndex = legAround(route, place.distance);
    auto& leg = route.legs[legIndex];
    auto direction = directionAt(route, legIndex, place.distance);
    auto metresAlongLeg = (place.distance - leg.startDistance) * leg.stretch;

    auto x =
        leg.start.x + leg.direction.x * metresAlongLeg + direction.z * place.side;
    auto z =
        leg.start.z + leg.direction.z * metresAlongLeg - direction.x * place.side;
    auto aboutFace = place.travel < 0.0 ? std::numbers::pi : 0.0;

    return WalkerPose {.position = {(float) x, (float) z},
                       .heading = std::atan2(direction.x, direction.z) + aboutFace
                                  + place.turn,
                       .distance = place.distance,
                       .pace = pace,
                       .metresWalked = metresWalked};
}
} // namespace blendiny::Pedestrians
