#include "CarCamera.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::View
{
using Movement::CarPose;
using Movement::CollisionWorld;
using Movement::PlanVector;

namespace
{
constexpr auto pi = std::numbers::pi;

constexpr auto yawRate = 8.6;
constexpr auto distanceRate = 5.6;
constexpr auto liftRate = 8.65;
constexpr auto groundRate = 14.0;

constexpr auto restingDistance = 6.45;
constexpr auto restingHeight = 2.36;
constexpr auto lowestHeight = 1.58;
constexpr auto liftPerLostMetre = 0.26;

constexpr auto lookHoldSeconds = 1.46;
constexpr auto recentringRate = 3.65;
constexpr auto recentringSpeed = 0.75;

constexpr auto halfTrack = 0.829;
constexpr auto steepestPitch = 0.26;
constexpr auto steepestRoll = 0.17;

constexpr auto gapToWall = 0.54;
constexpr auto sideClearance = 0.25;
constexpr auto sightStep = 0.1;
constexpr auto numSightRefinements = 10;

constexpr auto shortestTeleport = 2.0;

struct Mount
{
    double right = 0.0;
    double up = 0.0;
    double back = 0.0;
    double pitch = 0.0;
    float verticalFov = 0.f;
};

constexpr auto driverMount =
    Mount {-0.365, 1.126, 0.008, -0.16, eacp::Maths::radians(65.f)};
constexpr auto hoodMount =
    Mount {0.0, 1.188, -0.906, -0.073, eacp::Maths::radians(66.f)};

struct LookLimits
{
    double yaw = 0.0;
    double lowestPitch = 0.0;
    double highestPitch = 0.0;
};

constexpr auto chaseLimits = LookLimits {pi, -0.84, 0.157};
constexpr auto seatLimits = LookLimits {1.6, -0.75, 0.62};

double wrapped(double angle)
{
    return std::remainder(angle, 2.0 * pi);
}

PlanVector offsetFrom(const CarPose& car, double yaw, double ahead, double right)
{
    auto sine = std::sin(yaw);
    auto cosine = std::cos(yaw);

    return {car.x + sine * ahead + cosine * right,
            car.z - cosine * ahead + sine * right};
}

struct SightLine
{
    PlanVector at(double distance) const
    {
        return offsetFrom(car, yaw, -distance, 0.0);
    }

    bool isBlockedAt(double distance) const
    {
        auto isBlocked = [&](double right)
        {
            auto point = offsetFrom(car, yaw, -distance, right);
            return world.isInsideBuilding(point.rounded());
        };

        return isBlocked(0.0) || isBlocked(-sideClearance)
               || isBlocked(sideClearance);
    }

    double freeDistance(double wanted) const
    {
        auto free = 0.0;

        while (free < wanted + gapToWall)
        {
            auto next = free + sightStep;

            if (isBlockedAt(next))
                return std::clamp(wallBetween(free, next) - gapToWall, 0.0, wanted);

            free = next;
        }

        return wanted;
    }

    // Finds what is too thin for freeDistance() to notice.
    double steppedOutOfWalls(double distance) const
    {
        while (distance > 0.0 && isBlockedAt(distance))
            distance -= sightStep;

        return std::max(0.0, distance);
    }

    const CollisionWorld& world;
    CarPose car;
    double yaw = 0.0;

private:
    double wallBetween(double free, double blocked) const
    {
        for (auto pass = 0; pass < numSightRefinements; ++pass)
        {
            auto middle = (free + blocked) * 0.5;
            (isBlockedAt(middle) ? blocked : free) = middle;
        }

        return free;
    }
};
} // namespace

void CarCamera::Follower::snapTo(double newTarget)
{
    value = newTarget;
    target = newTarget;
}

void CarCamera::Follower::follow(double newTarget, double rate, double seconds)
{
    if (seconds <= 0.0)
        return;

    auto steadyLag = (newTarget - target) / (seconds * rate);
    auto settling = (value - target + steadyLag) * std::exp(-rate * seconds);

    value = newTarget - steadyLag + settling;
    target = newTarget;
}

CarStance CarStance::of(const CollisionWorld& world, const CarPose& car)
{
    constexpr auto halfWheelbase = Movement::Car::wheelbase * 0.5;

    auto floorAt = [&](double ahead, double right)
    {
        auto wheel = offsetFrom(car, car.yaw, ahead, right);
        return (double) world.floorHeight(wheel.rounded());
    };

    auto frontLeft = floorAt(halfWheelbase, -halfTrack);
    auto frontRight = floorAt(halfWheelbase, halfTrack);
    auto rearLeft = floorAt(-halfWheelbase, -halfTrack);
    auto rearRight = floorAt(-halfWheelbase, halfTrack);

    auto climb = (frontLeft + frontRight - rearLeft - rearRight) * 0.5;
    auto tilt = (frontRight + rearRight - frontLeft - rearLeft) * 0.5;

    return {
        (frontLeft + frontRight + rearLeft + rearRight) * 0.25,
        std::clamp(std::atan2(climb, Movement::Car::wheelbase),
                   -steepestPitch,
                   steepestPitch),
        std::clamp(std::atan2(tilt, 2.0 * halfTrack), -steepestRoll, steepestRoll)};
}

CarCamera::CarCamera(const CollisionWorld& world, const CarPose& car)
{
    snapTo(world, car);
}

void CarCamera::update(const CollisionWorld& world, const CarCameraInput& input)
{
    if (isTeleport(input))
        recentre();

    auto snap = isTeleport(input) || viewChanged || input.lookBack != wasLookingBack;

    turnHead(input);
    moveTo(world, input, snap);
}

void CarCamera::snapTo(const CollisionWorld& world, const CarPose& car, double speed)
{
    recentre();
    moveTo(world, {.car = car, .speed = speed}, true);
}

void CarCamera::setView(CarView newView)
{
    view = newView;
    viewChanged = true;
    recentre();
}

void CarCamera::showNextView()
{
    switch (view)
    {
        case CarView::Chase:
            return setView(CarView::Driver);
        case CarView::Driver:
            return setView(CarView::Hood);
        case CarView::Hood:
            return setView(CarView::Chase);
    }
}

bool CarCamera::isTeleport(const CarCameraInput& input) const
{
    auto moved = std::hypot(input.car.x - lastCar.x, input.car.z - lastCar.z);
    return moved > shortestTeleport + 2.0 * Movement::Car::maxSpeed * input.seconds;
}

void CarCamera::turnHead(const CarCameraInput& input)
{
    if (input.lookBack)
        return;

    if (input.look.x != 0.f || input.look.y != 0.f)
    {
        auto& limits = view == CarView::Chase ? chaseLimits : seatLimits;

        lookYaw = std::clamp(wrapped(lookYaw + input.look.x * radiansPerLookCount),
                             -limits.yaw,
                             limits.yaw);
        lookPitch = std::clamp(lookPitch - input.look.y * radiansPerLookCount,
                               limits.lowestPitch,
                               limits.highestPitch);
        secondsUntilRecentring = lookHoldSeconds;
        return;
    }

    auto secondsPastHold = std::max(0.0, input.seconds - secondsUntilRecentring);
    secondsUntilRecentring = std::max(0.0, secondsUntilRecentring - input.seconds);

    if (std::abs(input.speed) > recentringSpeed)
    {
        auto remaining = std::exp(-recentringRate * secondsPastHold);
        lookYaw *= remaining;
        lookPitch *= remaining;
    }
}

void CarCamera::recentre()
{
    lookYaw = 0.0;
    lookPitch = 0.0;
    secondsUntilRecentring = 0.0;
}

void CarCamera::moveTo(const CollisionWorld& world,
                       const CarCameraInput& input,
                       bool snap)
{
    auto stance = CarStance::of(world, input.car);
    auto yaw = trailingYaw.target + wrapped(input.car.yaw - trailingYaw.target);

    if (snap)
    {
        trailingYaw.snapTo(yaw);
        carHeight.snapTo(stance.height);
        carPitch.snapTo(stance.pitch);
        carRoll.snapTo(stance.roll);
    }
    else
    {
        trailingYaw.follow(yaw, yawRate, input.seconds);
        carHeight.follow(stance.height, groundRate, input.seconds);
        carPitch.follow(stance.pitch, groundRate, input.seconds);
        carRoll.follow(stance.roll, groundRate, input.seconds);
    }

    if (view == CarView::Chase || input.lookBack)
        chase(world, input, snap);
    else
        rideIn(input.car);

    lastCar = input.car;
    wasLookingBack = input.lookBack;
    viewChanged = false;
}

void CarCamera::chase(const CollisionWorld& world,
                      const CarCameraInput& input,
                      bool snap)
{
    auto fast = std::min(1.0, std::abs(input.speed) * 0.06);
    auto yaw = trailingYaw.value + (input.lookBack ? pi : lookYaw);
    auto wanted = (restingDistance + 0.56 * fast) * std::cos(lookPitch);

    auto sight = SightLine {world, input.car, yaw};
    auto free = sight.freeDistance(wanted);

    if (snap)
        distance.snapTo(free);
    else
        distance.follow(free, distanceRate, input.seconds);

    distance.value = sight.steppedOutOfWalls(std::min(distance.value, free));

    auto place = sight.at(distance.value);
    auto raise = (wanted - distance.value) * liftPerLostMetre;
    auto slope =
        std::clamp(world.floorHeight(place.rounded()) - carHeight.target, -1.0, 1.0);

    if (snap)
    {
        lift.snapTo(raise);
        slopeBehind.snapTo(slope);
    }
    else
    {
        lift.follow(raise, liftRate, input.seconds);
        slopeBehind.follow(slope, groundRate, input.seconds);
    }

    auto height = std::max(lowestHeight,
                           restingHeight + lift.value + 0.17 * fast
                               - 6.35 * std::sin(lookPitch) + slopeBehind.value);
    auto pitch = -std::atan2(height - 0.78, distance.value + 0.92)
                 + std::clamp(slopeBehind.value * 0.125, -0.105, 0.105);

    auto plan = place.rounded();
    pose.position = {plan.x, (float) (carHeight.value + height), plan.z};
    pose.yaw = (float) wrapped(yaw);
    pose.pitch = (float) pitch;
    pose.roll = 0.f;
    pose.verticalFov = eacp::Maths::radians((float) (54.0 + 3.0 * fast));
}

void CarCamera::rideIn(const CarPose& car)
{
    auto& mount = view == CarView::Driver ? driverMount : hoodMount;

    auto rolledRight =
        mount.right * std::cos(carRoll.value) - mount.up * std::sin(carRoll.value);
    auto rolledUp =
        mount.right * std::sin(carRoll.value) + mount.up * std::cos(carRoll.value);
    auto ahead =
        -mount.back * std::cos(carPitch.value) - rolledUp * std::sin(carPitch.value);
    auto up =
        rolledUp * std::cos(carPitch.value) - mount.back * std::sin(carPitch.value);

    auto plan = offsetFrom(car, car.yaw, ahead, rolledRight).rounded();
    pose.position = {plan.x, (float) (carHeight.value + up), plan.z};
    pose.yaw = (float) wrapped(car.yaw + lookYaw);
    pose.pitch =
        (float) (mount.pitch + carPitch.value * std::cos(lookYaw) + lookPitch);
    pose.roll = (float) (carRoll.value * std::cos(lookYaw));
    pose.verticalFov = mount.verticalFov;
}
} // namespace blendiny::View
