// Ported from Manhattan's city/crosswalks.js and city/walkers.js, Copyright (c) 2026
// Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarInTheWay.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

// Between the car's sides and the middle of a body.
constexpr auto steppingClearance = 0.324;
constexpr auto waitingClearance = 0.35;
constexpr auto touchClearance = 0.25;
constexpr auto clearanceToReturn = 0.32;
constexpr auto spareBeside = 0.1;
constexpr auto spareAhead = 0.05;

// Of someone who crosses the street, before the bumpers and beside the mirrors.
constexpr auto bumperClearance = 0.345;
constexpr auto mirrorClearance = 0.565;

// How far ahead of a moving car people mind it.
constexpr auto secondsToMakeWay = 2.4;
constexpr auto mostMetresToMakeWay = 8.0;
constexpr auto secondsToTouch = 0.25;
constexpr auto mostMetresToTouch = 1.5;

constexpr auto farthestWalkRound = 13.53;
constexpr auto sameLevelHeight = 0.91f;
} // namespace

CarInTheWay::CarInTheWay(const Traffic::PlayerCar& carToUse,
                         const Movement::CollisionWorld& worldToUse)
    : car(carToUse)
    , world(&worldToUse)
    , speedForward((double) car.velocity.x * car.forward.x
                   + (double) car.velocity.z * car.forward.z)
    , speed(std::hypot(car.velocity.x, car.velocity.z))
    , standsOnSidewalk(reachesOffRoad())
{
}

bool CarInTheWay::reachesOffRoad() const
{
    constexpr auto metresBetweenLooks = 0.5;

    auto looksAlong = (int) std::ceil(car.length / metresBetweenLooks);
    auto looksAcross = (int) std::ceil(car.width / metresBetweenLooks);

    for (auto a = 0; a <= looksAlong; ++a)
        for (auto b = 0; b <= looksAcross; ++b)
        {
            auto along = ((double) a / looksAlong - 0.5) * car.length;
            auto left = ((double) b / looksAcross - 0.5) * car.width;
            auto point = PlanVector {
                car.position.x + car.forward.x * along + car.forward.z * left,
                car.position.z + car.forward.z * along - car.forward.x * left};

            if (!world->isRoad(point.rounded()))
                return true;
        }

    return false;
}

PlanVector CarInTheWay::relative(World::PointXZ point) const
{
    auto x = (double) point.x - car.position.x;
    auto z = (double) point.z - car.position.z;
    return {x * car.forward.x + z * car.forward.z,
            x * car.forward.z - z * car.forward.x};
}

PlanVector CarInTheWay::relativeDirection(double heading) const
{
    auto x = std::sin(heading);
    auto z = std::cos(heading);
    return {x * car.forward.x + z * car.forward.z,
            x * car.forward.z - z * car.forward.x};
}

CarInTheWay::Box CarInTheWay::boxAfter(double seconds, double mostMetres) const
{
    auto box = Box {-car.length / 2.0, car.length / 2.0, car.width / 2.0};

    if (!isMoving())
        return box;

    auto metres = std::clamp(speedForward * seconds, -mostMetres, mostMetres);
    box.back += std::min(metres, 0.0);
    box.front += std::max(metres, 0.0);
    return box;
}

bool CarInTheWay::Box::contains(PlanVector place, double spare) const
{
    return place.x > back - spare && place.x < front + spare
           && std::abs(place.z) < halfWidth + spare;
}

bool CarInTheWay::isLevelWith(World::PointXZ point) const
{
    return std::abs(world->floorHeight(point) - car.roadHeight) < sameLevelHeight;
}

bool CarInTheWay::isInTheWayAt(World::PointXZ point) const
{
    return boxAfter(0.0, 0.0).contains(relative(point), steppingClearance)
           && isLevelWith(point);
}

bool CarInTheWay::touches(World::PointXZ point) const
{
    return boxAfter(secondsToTouch, mostMetresToTouch)
               .contains(relative(point), touchClearance)
           && isLevelWith(point);
}

bool CarInTheWay::leavesNoRoomAt(World::PointXZ point) const
{
    return boxAfter(secondsToTouch, mostMetresToTouch)
               .contains(relative(point), clearanceToReturn)
           && isLevelWith(point);
}

std::optional<double>
    CarInTheWay::metresTo(const Box& box, PlanVector place, PlanVector direction)
{
    constexpr auto parallel = 1e-5;

    auto first = 0.0;
    auto last = std::numeric_limits<double>::infinity();

    auto cross = [&](double start, double end, double from, double change)
    {
        if (std::abs(change) < parallel)
        {
            if (from <= start || from >= end)
                last = -1.0;

            return;
        }

        auto a = (start - from) / change;
        auto b = (end - from) / change;
        first = std::max(first, std::min(a, b));
        last = std::min(last, std::max(a, b));
    };

    cross(box.back, box.front, place.x, direction.x);
    cross(-box.halfWidth, box.halfWidth, place.z, direction.z);

    if (first > last)
        return {};

    return first;
}

std::optional<double> CarInTheWay::metresAhead(World::PointXZ point,
                                               double heading) const
{
    auto place = relative(point);
    auto direction = relativeDirection(heading);
    auto padded = [](Box box)
    {
        return Box {box.back - waitingClearance,
                    box.front + waitingClearance,
                    box.halfWidth + waitingClearance};
    };

    auto now = padded(boxAfter(0.0, 0.0));

    if (now.contains(place, 0.0))
    {
        auto toEnd = place.x > 0.0 ? now.front - place.x : place.x - now.back;
        auto toSide = now.halfWidth - std::abs(place.z);
        auto outwards =
            toEnd < toSide ? direction.x * place.x : direction.z * place.z;

        if (outwards < 0.0 && isLevelWith(point))
            return 0.0;

        return {};
    }

    auto soon = padded(boxAfter(secondsToMakeWay, mostMetresToMakeWay));
    auto metres = metresTo(soon.contains(place, 0.0) ? now : soon, place, direction);

    if (!metres || !isLevelWith(point))
        return {};

    return metres;
}

std::optional<double> CarInTheWay::metresAheadOnCrossing(World::PointXZ point,
                                                         double heading) const
{
    constexpr auto farthest = 6.0;
    constexpr auto farthestAhead = 3.12;

    auto place = relative(point);
    auto direction = relativeDirection(heading);

    if (std::hypot(place.x, place.z) > farthest
        || place.x * direction.x + place.z * direction.z >= 0.0)
        return {};

    auto halfLength = car.length / 2.0 + bumperClearance;
    auto box = Box {-halfLength, halfLength, car.width / 2.0 + mirrorClearance};
    auto metres = metresTo(box, place, direction);

    if (!metres || *metres > farthestAhead || !isLevelWith(point))
        return {};

    // On a skew crossing the way can enter the strip beside the car before it
    // reaches the bumper.
    constexpr auto mostlyAcross = 0.7;

    if (auto outside = std::abs(place.z) - box.halfWidth;
        outside >= 0.0 && std::abs(direction.z) > mostlyAcross)
        return outside / std::abs(direction.z);

    return metres;
}

std::optional<CarInTheWay::Outline> CarInTheWay::outlineFrom(World::PointXZ point,
                                                             double heading) const
{
    auto x = (double) car.position.x - point.x;
    auto z = (double) car.position.z - point.z;

    if (std::abs(x) > farthestWalkRound || std::abs(z) > farthestWalkRound
        || !isLevelWith(point))
        return {};

    auto box = boxAfter(secondsToMakeWay, mostMetresToMakeWay);
    auto middle = (box.front + box.back) / 2.0;
    x += car.forward.x * middle;
    z += car.forward.z * middle;

    auto direction = relativeDirection(heading);
    auto along = std::abs(direction.x);
    auto across = std::abs(direction.z);
    auto halfLength = (box.front - box.back) / 2.0;
    auto clearance = waitingClearance * (along + across);

    auto ahead = x * std::sin(heading) + z * std::cos(heading);
    auto left = x * std::cos(heading) - z * std::sin(heading);
    auto depth =
        along * halfLength + across * box.halfWidth + clearance + spareAhead;
    auto width =
        across * halfLength + along * box.halfWidth + clearance + spareBeside;

    return Outline {ahead - depth, ahead + depth, left + width, left - width};
}
} // namespace blendiny::Pedestrians
