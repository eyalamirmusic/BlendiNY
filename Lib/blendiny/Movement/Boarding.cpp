#include "Boarding.h"
#include "CarContact.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numeric>

namespace blendiny::Movement
{
using World::PointXZ;

namespace
{
constexpr auto narrowestStreet = 1.85f;
constexpr auto shortestSegment = 0.5;

struct Heading
{
    static Heading of(double yaw) { return {std::sin(yaw), -std::cos(yaw)}; }

    double yaw() const { return std::atan2(x, -z); }

    PlanVector from(PlanVector origin, double ahead, double right) const
    {
        return {origin.x + x * ahead - z * right, origin.z + z * ahead + x * right};
    }

    double x = 0.0;
    double z = -1.0;
};

// One direction of a street segment, seen from the walker.
struct Approach
{
    PlanVector nearest;
    Heading heading;

    double length = 0.0;
    double halfWidth = 0.0;
    bool isTwoWay = false;

    // From the segment's beginning, in the direction of travel, to `nearest`.
    double travelled = 0.0;

    // Lower is better, as are all scores here.
    double score = 0.0;
};

double streetPenalty(double alignment, double halfWidth, double length)
{
    return 95.0 * (1.0 - alignment) + 15.0 * std::max(0.0, 6.0 - halfWidth)
           + 2.0 * std::max(0.0, 12.0 - length);
}

bool runsBackwards(World::TravelDirection direction, double alignment)
{
    if (direction == World::TravelDirection::BothWays)
        return alignment < 0.0;

    return direction == World::TravelDirection::EndToStart;
}

// The point of a street's centreline nearest to another point.
struct StreetPoint
{
    PlanVector position;

    // From the segment's start to its end.
    Heading heading;

    double length = 0.0;
    double fromStart = 0.0;
    double distance = 0.0;
};

std::optional<StreetPoint> nearestOnStreet(const World::StreetSegment& street,
                                           PlanVector point)
{
    auto start = PlanVector {street.start.x, street.start.z};
    auto acrossX = street.end.x - start.x;
    auto acrossZ = street.end.z - start.z;
    auto length = std::hypot(acrossX, acrossZ);

    if (length < shortestSegment)
        return {};

    auto heading = Heading {acrossX / length, acrossZ / length};
    auto along =
        std::clamp((point.x - start.x) * heading.x + (point.z - start.z) * heading.z,
                   0.0,
                   length);
    auto nearest = heading.from(start, along, 0.0);
    auto distance = std::hypot(nearest.x - point.x, nearest.z - point.z);

    return StreetPoint {nearest, heading, length, along, distance};
}

std::optional<Approach> approachTo(const World::StreetSegment& street,
                                   PlanVector walker,
                                   Heading looking,
                                   double farthest)
{
    auto found = nearestOnStreet(street, walker);

    if (!found || found->distance > farthest)
        return {};

    auto [nearest, heading, length, along, distance] = *found;
    auto alignment = heading.x * looking.x + heading.z * looking.z;

    if (runsBackwards(street.direction, alignment))
    {
        heading = {-heading.x, -heading.z};
        alignment = -alignment;
        along = length - along;
    }

    auto halfWidth = (double) street.halfWidth;

    return Approach {nearest,
                     heading,
                     length,
                     halfWidth,
                     street.direction == World::TravelDirection::BothWays,
                     along,
                     distance * distance
                         + streetPenalty(alignment, halfWidth, length)};
}

bool isOpenRoad(const CollisionWorld& world, PlanVector point)
{
    auto rounded = point.rounded();
    return world.isRoad(rounded)
           && world.canStand(rounded, world.floorHeight(rounded));
}

struct HalfSize
{
    double length = 0.0;
    double width = 0.0;
};

bool isClearOfFixedBodies(const CollisionWorld& world,
                          PlanVector middle,
                          Heading heading,
                          HalfSize halfSize)
{
    auto area = Body {.pose = {middle.x, middle.z, heading.yaw()},
                      .halfLength = halfSize.length,
                      .halfWidth = halfSize.width};
    return !world.getParkedBodies().overlap(area) && !world.getPosts().overlap(area);
}

bool isClearOfMovingCars(std::span<const Body> movingCars, const Body& area)
{
    constexpr auto beyondEnds = 1.5;
    constexpr auto besideSides = 0.44;

    return std::ranges::none_of(movingCars,
                                [&](Body car)
                                {
                                    car.halfLength += beyondEnds;
                                    car.halfWidth += besideSides;
                                    return contactBetween(area, car).has_value();
                                });
}

bool isClearOfMovingCars(std::span<const Body> movingCars,
                         const StandingPlace& place)
{
    auto point = Body {.pose = {place.position.x, place.position.z}};
    return isClearOfMovingCars(movingCars, point);
}

// Wider than what canPlaceCar() asks for, with road left to drive off on.
bool hasRoomToStart(const CollisionWorld& world,
                    std::span<const Body> movingCars,
                    PlanVector middle,
                    Heading heading)
{
    constexpr auto side = 0.99;
    constexpr auto corner = 1.69;
    constexpr auto bumper = 2.36;
    constexpr auto roadAhead = 4.25;

    struct Probe
    {
        double ahead = 0.0;
        double right = 0.0;
    };

    constexpr auto probes = std::array {Probe {0.0, 0.0},
                                        Probe {roadAhead, 0.0},
                                        Probe {bumper, 0.0},
                                        Probe {-bumper, 0.0},
                                        Probe {corner, -side},
                                        Probe {corner, side},
                                        Probe {-corner, -side},
                                        Probe {-corner, side},
                                        Probe {0.0, -side},
                                        Probe {0.0, side}};

    auto car = bodyOf({.x = middle.x, .z = middle.z, .yaw = heading.yaw()});

    return isClearOfFixedBodies(world, middle, heading, {3.88, 1.115})
           && isClearOfMovingCars(movingCars, car)
           && std::ranges::all_of(
               probes,
               [&](const Probe& probe)
               {
                   return isOpenRoad(world,
                                     heading.from(middle, probe.ahead, probe.right));
               });
}

// Prefers a lane that a new car can drive off along.
double blockedLanePenalty(const CollisionWorld& world,
                          PlanVector middle,
                          Heading heading)
{
    if (isClearOfFixedBodies(
            world, heading.from(middle, 16.0, 0.0), heading, {16.0, 1.04}))
        return 0.0;

    auto isClearNearby = isClearOfFixedBodies(
        world, heading.from(middle, 6.8, 0.0), heading, {6.8, 1.075});

    return isClearNearby ? 109.0 : 270.0;
}

struct BestPlace
{
    void consider(const CollisionWorld& world, const Approach& approach)
    {
        constexpr auto shifts =
            std::array {0.0, -6.8, 6.8, -13.7, 13.7, -21.0, 21.0, -29.0, 29.0};

        auto fromCrossing = std::min(approach.length * 0.27, 9.0);
        auto awayFromCrossing = std::clamp(approach.travelled,
                                           fromCrossing,
                                           approach.length - fromCrossing)
                                - approach.travelled;

        for (auto shift: shifts)
            considerLanes(world, approach, awayFromCrossing + shift);
    }

    void considerLanes(const CollisionWorld& world,
                       const Approach& approach,
                       double ahead)
    {
        constexpr auto fromSegmentEnd = 0.25;
        auto along = approach.travelled + ahead;

        if (along < fromSegmentEnd || along > approach.length - fromSegmentEnd)
            return;

        if (approach.isTwoWay)
        {
            auto lane = approach.halfWidth >= 3.35
                            ? std::min(approach.halfWidth * 0.42, 2.35)
                            : 0.62;
            considerEach(
                world, approach, ahead, lane, {lane, lane + 2.98, lane * 0.62, 0.0});
        }
        else if (approach.halfWidth >= 6.0)
            considerEach(
                world, approach, ahead, 0.0, {0.0, 3.06, -3.06, 1.55, -1.55});
        else
            considerEach(world, approach, ahead, 0.0, {0.0, 1.24, -1.24});
    }

    void considerEach(const CollisionWorld& world,
                      const Approach& approach,
                      double ahead,
                      double preferredLane,
                      std::initializer_list<double> lanes)
    {
        constexpr auto carHalfWidth = 0.99;

        for (auto lane: lanes)
        {
            auto candidateScore = approach.score + ahead * ahead
                                  + 5.0 * std::abs(lane - preferredLane);

            if (candidateScore >= score
                || std::abs(lane) > approach.halfWidth - carHalfWidth)
                continue;

            auto middle = approach.heading.from(approach.nearest, ahead, lane);

            if (!hasRoomToStart(world, movingCars, middle, approach.heading))
                continue;

            candidateScore += blockedLanePenalty(world, middle, approach.heading);

            if (candidateScore >= score)
                continue;

            pose = CarPose {middle.x, middle.z, approach.heading.yaw()};
            score = candidateScore;
        }
    }

    std::span<const Body> movingCars;
    std::optional<CarPose> pose {};
    double score = std::numeric_limits<double>::infinity();
};

bool coversWalker(const CarPose& pose, PlanVector walker)
{
    auto heading = Heading::of(pose.yaw);
    auto x = walker.x - pose.x;
    auto z = walker.z - pose.z;

    return std::abs(z * heading.x - x * heading.z) <= 1.28
           && std::abs(x * heading.x + z * heading.z) <= 2.73;
}

CarPose movedOffWalker(const CollisionWorld& world,
                       std::span<const Body> movingCars,
                       const CarPose& pose,
                       PlanVector walker)
{
    struct Offset
    {
        double right = 0.0;
        double ahead = 0.0;
    };

    // The first three leave the walker by the driver's door, the others behind the
    // car or in front of it.
    constexpr auto offsets = std::array {Offset {2.28, 0.77},
                                         Offset {1.64, 0.84},
                                         Offset {1.63, 2.01},
                                         Offset {0.0, 3.18},
                                         Offset {0.0, -3.18}};

    if (!coversWalker(pose, walker))
        return pose;

    auto heading = Heading::of(pose.yaw);

    for (auto [right, ahead]: offsets)
    {
        auto middle = heading.from(walker, ahead, right);

        if (hasRoomToStart(world, movingCars, middle, heading))
            return {middle.x, middle.z, pose.yaw};
    }

    return pose;
}

// Keeps a driver from getting out through a building.
bool canWalkStraight(const CollisionWorld& world, PlanVector from, PlanVector to)
{
    constexpr auto stride = 0.25;
    auto numStrides =
        (int) std::ceil(std::hypot(to.x - from.x, to.z - from.z) / stride);

    for (auto index = 1; index <= numStrides; ++index)
    {
        auto share = (double) index / numStrides;
        auto point = PlanVector {std::lerp(from.x, to.x, share),
                                 std::lerp(from.z, to.z, share)}
                         .rounded();

        if (!world.canStand(point, world.floorHeight(point)))
            return false;
    }

    return true;
}

std::optional<StandingPlace>
    placeExactlyAt(const CollisionWorld& world, PlanVector point, double yaw)
{
    auto wanted = point.rounded();
    auto place = findStandingPlace(world, wanted, yaw);

    if (place && place->position == wanted)
        return place;

    return {};
}
} // namespace

PlanVector PickupStreets::PlacedStreet::centre() const
{
    return {std::midpoint((double) segment.start.x, (double) segment.end.x),
            std::midpoint((double) segment.start.z, (double) segment.end.z)};
}

double PickupStreets::PlacedStreet::reach() const
{
    return std::hypot((double) segment.end.x - segment.start.x,
                      (double) segment.end.z - segment.start.z)
           / 2.0;
}

PickupStreets::PickupStreets(eacp::Span<const World::Tile> tiles)
{
    auto placed = eacp::Vector<PlacedStreet> {};

    for (auto& tile: tiles)
        for (auto& street: tile.streets)
            if (street.roadClass == World::RoadClass::Street
                && street.halfWidth > narrowestStreet)
            {
                streets.add(street);
                placed.add({street});
                widestHalfWidth =
                    std::max(widestHalfWidth, (double) street.halfWidth);
            }

    placedStreets = PlanGrid<PlacedStreet> {placed};
}

std::optional<double> PickupStreets::yawAlongStreet(const CarPose& car) const
{
    constexpr auto besideStreet = 1.0;
    constexpr auto crossingPenalty = 10.0;
    constexpr auto leastAlignment = 0.85;

    // No street further away can score better than one that the car is on.
    auto searchRadius =
        std::sqrt(std::pow(widestHalfWidth + besideStreet, 2.0) + crossingPenalty);

    auto middle = PlanVector {car.x, car.z};
    auto facing = Heading::of(car.yaw);
    auto lowestScore = std::numeric_limits<double>::infinity();
    auto yaw = std::optional<double> {};

    auto consider = [&](const PlacedStreet& street)
    {
        auto found = nearestOnStreet(street.segment, middle);

        if (!found)
            return;

        auto heading = found->heading;
        auto alignment = heading.x * facing.x + heading.z * facing.z;
        auto score = found->distance * found->distance
                     + crossingPenalty * (1.0 - std::abs(alignment));

        if (score >= lowestScore)
            return;

        lowestScore = score;
        yaw.reset();

        if (found->distance < street.segment.halfWidth + besideStreet
            && std::abs(alignment) > leastAlignment)
            yaw = alignment < 0.0 ? Heading {-heading.x, -heading.z}.yaw()
                                  : heading.yaw();
    };

    placedStreets.forEachWithin(middle, searchRadius, consider);
    return yaw;
}

std::optional<CarPose>
    PickupStreets::findPlaceForCar(const CollisionWorld& world,
                                   PlanVector walker,
                                   double yaw,
                                   std::span<const Body> movingCars) const
{
    auto pose = findLane(world, walker, yaw, reach, movingCars);

    if (!pose)
        return {};

    return movedOffWalker(world, movingCars, *pose, walker);
}

std::optional<CarPose>
    PickupStreets::findPlaceFromTheAir(const CollisionWorld& world,
                                       PlanVector point,
                                       double yaw,
                                       std::span<const Body> movingCars) const
{
    return findLane(world, point, yaw, reachFromTheAir, movingCars);
}

std::optional<CarPose>
    PickupStreets::findLane(const CollisionWorld& world,
                            PlanVector from,
                            double yaw,
                            double farthest,
                            std::span<const Body> movingCars) const
{
    auto looking = Heading::of(yaw);
    auto approaches = eacp::Vector<Approach> {};

    for (auto& street: streets)
        if (auto approach = approachTo(street, from, looking, farthest))
            approaches.add(*approach);

    std::ranges::stable_sort(approaches, {}, &Approach::score);

    auto best = BestPlace {movingCars};

    for (auto& approach: approaches)
    {
        if (approach.score > best.score)
            break;

        best.consider(world, approach);
    }

    return best.pose;
}

bool canLeave(const Car& car)
{
    return std::abs(car.speed) <= 0.025 && std::abs(car.slide) <= 0.06
           && std::abs(car.spin) <= 0.045;
}

std::optional<StandingPlace> findWayOut(const CollisionWorld& world,
                                        const Car& car,
                                        std::span<const Body> movingCars)
{
    if (!canLeave(car))
        return {};

    auto nearestToCar = findStandingPlace(world, car.position(), car.yaw);

    if (!nearestToCar)
        return {};

    auto middle = PlanVector {car.x, car.z};
    auto heading = Heading::of(car.yaw);
    auto onRoad = std::optional<StandingPlace> {};

    for (auto distance:
         {1.55, 2.07, 2.83, 3.95, 5.36, 6.7, 8.2, 9.45, 10.6, 12.5, 14.6})
        for (auto right: {-distance, distance})
            for (auto ahead: {0.0, 1.34, -1.34})
            {
                auto point = heading.from(middle, ahead, right);

                if (!canWalkStraight(world, middle, point))
                    continue;

                auto place = placeExactlyAt(world, point, car.yaw);

                if (!place || !isClearOfMovingCars(movingCars, *place))
                    continue;

                if (!world.isRoad(place->position))
                    return place;

                if (!onRoad)
                    onRoad = place;
            }

    if (onRoad || !isClearOfMovingCars(movingCars, *nearestToCar))
        return onRoad;

    return nearestToCar;
}
} // namespace blendiny::Movement
