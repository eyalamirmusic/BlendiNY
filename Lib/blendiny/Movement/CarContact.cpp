#include "CarContact.h"
#include "PlanAxes.h"
#include "StruckBodies.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Movement
{
namespace
{
constexpr auto bumperSample = 2.22;
constexpr auto sideSample = 0.85;
constexpr auto cornerSample = 1.55;

constexpr auto bumperReach = 2.37;
constexpr auto sideReach = 0.942;

constexpr auto yawInertiaPerMass = 2.24;
constexpr auto fastestSpin = 1.94;
constexpr auto fastestSpinFromBody = 2.64;
constexpr auto fastestSpinOfBody = 2.86;
constexpr auto fastestSlide = 7.8;
constexpr auto fastestRebound = 9.8;
constexpr auto fastestPushFromFixed = 3.4;

constexpr auto newHitSpeed = 0.62;
constexpr auto secondsBeforeAnotherHit = 0.265;
constexpr auto secondsUntilHitIsForgotten = 1.6;

struct SamplePlace
{
    double across = 0.0;
    double along = 0.0;
};

// The middle comes last, so that the edges decide where a contact is.
constexpr auto samplePlaces = std::array {SamplePlace {0.0, bumperSample},
                                          SamplePlace {0.0, -bumperSample},
                                          SamplePlace {-sideSample, cornerSample},
                                          SamplePlace {sideSample, cornerSample},
                                          SamplePlace {-sideSample, -cornerSample},
                                          SamplePlace {sideSample, -cornerSample},
                                          SamplePlace {-sideSample, 0.0},
                                          SamplePlace {sideSample, 0.0},
                                          SamplePlace {0.0, 0.0}};

struct SampleMove
{
    PlanVector at(double share) const
    {
        return {std::lerp(from.x, to.x, share), std::lerp(from.z, to.z, share)};
    }

    PlanVector backwards() const { return {from.x - to.x, from.z - to.z}; }

    PlanVector from;
    PlanVector to;
};

// `blockedShare` is a share of the move that ends on blocked ground.
double shareBeforeBlocked(const CollisionWorld& world,
                          const SampleMove& move,
                          double blockedShare)
{
    constexpr auto numHalvings = 5;
    auto freeShare = 0.0;

    for (auto count = 0; count < numHalvings; ++count)
    {
        auto middle = (freeShare + blockedShare) / 2.0;
        auto isFree = world.canDrive(move.at(middle).rounded());
        (isFree ? freeShare : blockedShare) = middle;
    }

    return blockedShare;
}

PlanVector directionOfFreeGround(const CollisionWorld& world, PlanVector point)
{
    constexpr auto numDirections = 16;
    constexpr auto radius = 0.114;
    auto sum = PlanVector {};

    for (auto index = 0; index < numDirections; ++index)
    {
        auto angle = 2.0 * std::numbers::pi * index / numDirections;
        auto direction = PlanVector {std::cos(angle), std::sin(angle)};
        auto around = PlanVector {point.x + radius * direction.x,
                                  point.z + radius * direction.z};

        if (world.canDrive(around.rounded()))
        {
            sum.x += direction.x;
            sum.z += direction.z;
        }
    }

    return sum;
}

PlanVector contactNormal(const CollisionWorld& world,
                         PlanVector point,
                         PlanVector backwards,
                         PlanVector carForward)
{
    auto normal = directionOfFreeGround(world, point);

    if (normal.x * backwards.x + normal.z * backwards.z < 1e-6)
        normal = backwards;

    auto length = std::hypot(normal.x, normal.z);

    if (length < 1e-8)
        return {-carForward.x, -carForward.z};

    return {normal.x / length, normal.z / length};
}

bool isNewHit(const std::optional<WallHit>& previous, const WallHit& hit)
{
    auto closingSpeed = hit.closingSpeed;

    if (closingSpeed <= newHitSpeed)
        return false;

    if (!previous || previous->secondsAgo >= secondsUntilHitIsForgotten
        || previous->bodyId != hit.bodyId)
        return true;

    return previous->secondsAgo >= secondsBeforeAnotherHit
           && closingSpeed > std::max(1.64, 0.24 * previous->closingSpeed);
}

// Returns the share of the closing speed that the hit gives back.
double registerNewHit(Car& car, const WallHit& hit, double normalAlong)
{
    auto closingSpeed = hit.closingSpeed;
    car.lastHit = hit;

    if (closingSpeed > 3.5 && std::abs(normalAlong) > 0.67)
        car.secondsWithoutPedals = std::min(0.52, 0.208 + 0.018 * closingSpeed);

    return std::min(0.193, closingSpeed * 0.022);
}

void limitVelocity(Car& car)
{
    car.speed = std::clamp(car.speed, -fastestRebound, Car::maxSpeed);
    car.slide = std::clamp(car.slide, -fastestSlide, fastestSlide);
}

bool isNearlyStill(const Car& car, double speedBefore, double closingSpeed)
{
    auto slide = std::abs(car.slide);
    auto spin = std::abs(car.spin);

    auto wasCreeping = std::abs(speedBefore) < 0.44 && closingSpeed < 1.35
                       && slide < 0.48 && spin < 0.32;

    return wasCreeping
           || (std::abs(car.speed) < 0.105 && slide < 0.17 && spin < 0.14);
}

struct FixedHit
{
    // Unit length, towards the car.
    PlanVector normal;

    // How far off the car's middle the hit pushes, positive when it turns the car
    // clockwise.
    double lever = 0.0;

    WallHit hit;

    // How fast the thing itself moves along the normal.
    double surfaceSpeed = 0.0;
};

void collideWithFixed(Car& car, const FixedHit& fixedHit, double seconds)
{
    auto& [normal, lever, hit, surfaceSpeed] = fixedHit;
    auto closing = hit.closingSpeed;

    auto axes = PlanAxes {car.yaw};
    auto normalAlong = axes.alongOf(normal);
    auto normalAcross = axes.acrossOf(normal);

    auto speedBefore = car.speed;
    auto bounce =
        isNewHit(car.lastHit, hit) ? registerNewHit(car, hit, normalAlong) : 0.0;

    auto impulse =
        closing * (1.0 + bounce) / (1.0 + lever * lever / yawInertiaPerMass);

    car.speed += normalAlong * impulse;
    car.slide += normalAcross * impulse;
    car.spin = std::clamp(
        car.spin + impulse * lever / yawInertiaPerMass, -fastestSpin, fastestSpin);

    auto stillEntering = std::min(0.0,
                                  car.speed * normalAlong + car.slide * normalAcross
                                      - surfaceSpeed - 0.8 * bounce * closing);
    auto lostToFriction = (car.speed * normalAcross - car.slide * normalAlong)
                          * std::min(0.23, 0.061 * impulse + 0.43 * seconds);

    car.speed -= normalAlong * stillEntering + normalAcross * lostToFriction;
    car.slide -= normalAcross * stillEntering - normalAlong * lostToFriction;

    limitVelocity(car);

    if (isNearlyStill(car, speedBefore, closing))
        car.speed = car.slide = car.spin = 0.0;
}
} // namespace

std::array<PlanVector, 9> sampledPoints(const CarPose& pose)
{
    auto axes = PlanAxes {pose.yaw};
    auto points = std::array<PlanVector, samplePlaces.size()> {};

    for (auto index = std::size_t {0}; index < points.size(); ++index)
    {
        auto [across, along] = samplePlaces[index];
        points[index] = {pose.x + across * axes.right.x + along * axes.forward.x,
                         pose.z + across * axes.right.z + along * axes.forward.z};
    }

    return points;
}

bool canPlaceCar(const CollisionWorld& world, const CarPose& pose)
{
    return std::ranges::all_of(sampledPoints(pose),
                               [&](PlanVector point)
                               { return world.canDrive(point.rounded()); });
}

CarContact
    firstContact(const CollisionWorld& world, const CarPose& from, const CarPose& to)
{
    auto starts = sampledPoints(from);
    auto ends = sampledPoints(to);

    auto found = false;
    auto firstShare = 1.0;
    auto place = SamplePlace {};
    auto move = SampleMove {{from.x, from.z}, {to.x, to.z}};

    for (auto index = std::size_t {0}; index < ends.size(); ++index)
    {
        auto candidate = SampleMove {starts[index], ends[index]};

        if (world.canDrive(candidate.to.rounded())
            || world.canDrive(candidate.at(firstShare).rounded()))
            continue;

        auto share = shareBeforeBlocked(world, candidate, firstShare);

        if (found && share >= firstShare)
            continue;

        found = true;
        firstShare = share;
        place = samplePlaces[index];
        move = candidate;
    }

    constexpr auto nearBumper = 2.0;
    constexpr auto alongPerMetre = 1.0 / 2.27;

    auto normal = contactNormal(
        world, move.at(firstShare), move.backwards(), PlanAxes {from.yaw}.forward);
    auto along = std::abs(place.along) > nearBumper ? std::copysign(1.0, place.along)
                                                    : place.along * alongPerMetre;

    return {normal, along, place.across / sideSample};
}

double distanceToClear(const CarContact& contact,
                       const CarPose& from,
                       const CarPose& to)
{
    constexpr auto spare = 0.002;

    auto axes = PlanAxes {from.yaw};
    auto& normal = contact.normal;
    auto entered = (from.x - to.x) * normal.x + (from.z - to.z) * normal.z;
    auto lever = axes.acrossOf(normal) * contact.along * bumperSample
                 - axes.alongOf(normal) * contact.across * sideSample;

    return std::max(0.0, entered - lever * (to.yaw - from.yaw)) + spare;
}

void collide(Car& car, const CarContact& contact, double turnRate, double seconds)
{
    auto axes = PlanAxes {car.yaw};
    auto normalAlong = axes.alongOf(contact.normal);
    auto normalAcross = axes.acrossOf(contact.normal);
    auto lever = contact.along * bumperReach * normalAcross
                 - contact.across * sideReach * normalAlong;

    auto leavingSpeed = car.speed * normalAlong + car.slide * normalAcross;
    auto closing = std::max(0.0, -leavingSpeed - lever * turnRate);

    collideWithFixed(car, {contact.normal, lever, WallHit {closing}}, seconds);
}

Body bodyOf(const Car& car)
{
    constexpr auto halfLength = 2.465;
    constexpr auto halfWidth = 1.0;
    constexpr auto mass = 1860.0;

    auto axes = PlanAxes {car.yaw};
    auto body = Body::box(car.pose(), halfLength, halfWidth, mass);
    body.yawInertia = mass * yawInertiaPerMass;
    body.velocity = {car.speed * axes.forward.x + car.slide * axes.right.x,
                     car.speed * axes.forward.z + car.slide * axes.right.z};
    body.spin = car.spin;

    return body;
}

void collide(Car& car,
             Body& other,
             const BodyContact& contact,
             double turnRate,
             double seconds)
{
    auto body = bodyOf(car);
    body.spin = turnRate;

    auto closing = closingSpeed(body, other, contact);

    if (closing <= 0.0)
        return;

    auto axes = PlanAxes {car.yaw};
    auto& normal = contact.normal;
    auto normalAlong = axes.alongOf(normal);
    auto hit = WallHit {.closingSpeed = closing, .bodyId = other.id};

    if (other.mass == Body::unmovable)
    {
        auto offset = PlanVector {contact.point.x - car.x, contact.point.z - car.z};
        auto lever = axes.alongOf(offset) * axes.acrossOf(normal)
                     - axes.acrossOf(offset) * normalAlong;
        auto surfaceSpeed =
            std::min(fastestPushFromFixed,
                     other.velocity.x * normal.x + other.velocity.z * normal.z);

        collideWithFixed(car, {normal, lever, hit, surfaceSpeed}, seconds);
        return;
    }

    auto speedBefore = car.speed;
    auto isNew = isNewHit(car.lastHit, hit);
    auto bounce = isNew ? registerNewHit(car, hit, normalAlong) : 0.0;

    auto impulse = contactImpulse(body, other, contact, bounce);
    body.push(impulse, contact.point);

    other.push({-impulse.x, -impulse.z}, contact.point);
    other.spin = std::clamp(other.spin, -fastestSpinOfBody, fastestSpinOfBody);

    car.speed = axes.alongOf(body.velocity);
    car.slide = axes.acrossOf(body.velocity);
    car.spin = std::clamp(
        car.spin + body.spin - turnRate, -fastestSpinFromBody, fastestSpinFromBody);
    limitVelocity(car);

    if (!isNew && isNearlyStill(car, speedBefore, closing))
        car.speed = car.slide = car.spin = 0.0;
}

void separate(Car& car,
              std::span<Body> others,
              const CollisionWorld& world,
              double seconds)
{
    constexpr auto spare = 0.002;
    constexpr auto numPasses = 4;

    for (auto pass = 1; pass <= numPasses; ++pass)
        for (auto& other: others)
        {
            auto contact = contactBetween(bodyOf(car), other);

            if (!contact)
                continue;

            auto before = other;
            collide(car, other, *contact, car.spin, seconds);

            auto& normal = contact->normal;
            auto distance = contact->depth + spare;
            auto isMovable = other.mass != Body::unmovable && !other.keepsLane;
            auto shareByMass =
                isMovable ? other.mass / (other.mass + bodyOf(car).mass) : 1.0;

            auto hasRoomFor = [&](double share)
            {
                return canPlaceCar(world,
                                   {car.x + share * distance * normal.x,
                                    car.z + share * distance * normal.z,
                                    car.yaw});
            };

            auto onlyOtherMoves = isMovable && pass == numPasses;
            auto carShare = 0.0;

            if (!onlyOtherMoves)
            {
                if (!isKnockedAway(before, other) && hasRoomFor(1.0))
                    carShare = 1.0;
                else if (hasRoomFor(shareByMass))
                    carShare = shareByMass;
            }

            car.x += carShare * distance * normal.x;
            car.z += carShare * distance * normal.z;

            if (isMovable)
            {
                other.pose.x -= (1.0 - carShare) * distance * normal.x;
                other.pose.z -= (1.0 - carShare) * distance * normal.z;
            }
        }
}
} // namespace blendiny::Movement
