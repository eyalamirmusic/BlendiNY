#include "Car.h"
#include "CarContact.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Movement
{
namespace
{
constexpr auto stepsPerSecond = 65.0;
constexpr auto restBeforeReverse = 0.32;
constexpr auto brakeDeceleration = 7.9;
constexpr auto handbrakeDeceleration = 10.6;
constexpr auto decelerationAfterHit = 3.45;
constexpr auto maxWheelAngle = 0.58;

double movedTowards(double value, double target, double maxChange)
{
    return value + std::clamp(target - value, -maxChange, maxChange);
}

double wrappedAngle(double angle)
{
    return std::remainder(angle, eacp::Maths::radians(360.0));
}

struct Pedals
{
    Pedals(const DriverInput& input, double speed)
        : gas(input.throttle > 0.0)
        , back(input.brake > 0.0)
    {
        auto useThrottle = gas && (!back || speed < 0.0);
        pressure = std::clamp(useThrottle ? input.throttle : input.brake, 0.0, 1.0);

        auto stillSpeed = pressure == 1.0 ? 0.02 : 0.0;
        braking = input.handbrake || (gas && back) || (back && speed > stillSpeed)
                  || (gas && speed < -stillSpeed);
    }

    bool gas = false;
    bool back = false;
    bool braking = false;
    double pressure = 0.0;
};

double coastingDeceleration(double speed)
{
    return 1.02 + 0.0046 * speed * speed;
}

// Rolling resistance fades near zero, so a light pedal can still move the car.
double pedalAcceleration(double pressure,
                         double fullAcceleration,
                         double speed,
                         double resistanceOnset)
{
    auto resistance = coastingDeceleration(speed)
                      * std::min(1.0, std::abs(speed) * resistanceOnset);

    return std::lerp(-resistance, fullAcceleration, pressure);
}

double thrust(double speed, double grip)
{
    auto absSpeed = std::abs(speed);
    auto wheelspin =
        (1.0 - grip) * 0.43 * std::clamp(1.0 - absSpeed * 0.075, 0.0, 1.0);

    return std::max(1.2, 5.33 - 0.155 * absSpeed) * (1.0 - wheelspin);
}

double reverseThrust(double grip)
{
    return 3.6 * std::lerp(0.66, 1.0, grip);
}

double
    brakingDeceleration(double pressure, bool handbrake, double speed, double grip)
{
    if (handbrake)
        return handbrakeDeceleration * grip;

    return std::lerp(
        coastingDeceleration(speed), brakeDeceleration * grip, pressure);
}

double nextSpeed(const Car& car,
                 const Pedals& pedals,
                 bool handbrake,
                 double grip,
                 double seconds)
{
    auto speed = car.speed;

    if (car.secondsWithoutPedals > 0.0)
        return movedTowards(speed, 0.0, seconds * decelerationAfterHit);

    if (pedals.braking)
    {
        auto deceleration =
            brakingDeceleration(pedals.pressure, handbrake, speed, grip);
        return movedTowards(speed, 0.0, seconds * deceleration);
    }

    if (pedals.gas)
    {
        auto acceleration =
            pedalAcceleration(pedals.pressure, thrust(speed, grip), speed, 0.26);
        return std::clamp(speed + seconds * acceleration, 0.0, Car::maxSpeed);
    }

    if (pedals.back && car.secondsUntilReverse <= 0.0)
    {
        auto acceleration =
            pedalAcceleration(pedals.pressure, reverseThrust(grip), speed, 0.41);
        return std::clamp(
            speed - seconds * acceleration, -Car::maxReverseSpeed, 0.0);
    }

    return movedTowards(speed, 0.0, seconds * coastingDeceleration(speed));
}

double nextWheelAngle(const Car& car, double steering, double seconds)
{
    auto limit = maxWheelAngle / (1.0 + 0.011 * car.speed * car.speed);
    auto rate = (steering != 0.0 ? 1.54 : 2.72)
                * std::lerp(0.36, 1.0, limit / maxWheelAngle);

    return movedTowards(car.wheelAngle, steering * limit, seconds * rate);
}

// The share of a turn lost to a wet road.
double understeer(const Car& car, double grip, bool braking)
{
    if (std::abs(car.speed) <= 2.8)
        return 0.0;

    auto lateralAcceleration =
        car.speed * car.speed * std::abs(std::tan(car.wheelAngle)) / Car::wheelbase;
    auto excess = std::clamp((lateralAcceleration - 2.66) / 8.4, 0.0, 1.0);

    return (1.0 - grip) * excess * (braking ? 1.19 : 0.83);
}

bool isSkidding(const Car& car)
{
    return car.slide != 0.0 || car.spin != 0.0;
}

double yawChange(const Car& car,
                 const DriverInput& input,
                 const RoadConditions& road,
                 bool braking,
                 double distance,
                 double seconds)
{
    auto isDrivingStraight = input.steering == 0.0
                             && std::abs(car.wheelAngle) < 0.002 && car.speed > 2.0
                             && !isSkidding(car);

    if (road.laneYaw && isDrivingStraight)
    {
        auto offLane = wrappedAngle(*road.laneYaw - car.yaw);

        if (std::abs(offLane) < 0.067)
            return offLane * -std::expm1(-2.85 * seconds);
    }

    return -distance * std::tan(car.wheelAngle) / Car::wheelbase
           * (1.0 - understeer(car, road.grip(), braking));
}

// Moves the middle of the car so that the rear axle follows the path.
CarPose movedAlongPath(const CarPose& pose, double distance, double turn)
{
    auto newYaw = pose.yaw + turn;
    auto alongNew = (distance + Car::wheelbase) / 2.0;
    auto alongOld = distance - alongNew;

    return {pose.x + alongOld * std::sin(pose.yaw) + alongNew * std::sin(newYaw),
            pose.z - alongOld * std::cos(pose.yaw) - alongNew * std::cos(newYaw),
            newYaw};
}

// Turns the car's velocity into its new heading while the tyres regain their grip.
CarPose skidded(Car& car, CarPose pose, double grip, double seconds)
{
    auto turn = car.spin * seconds;
    auto sine = std::sin(turn);
    auto cosine = std::cos(turn);

    pose.x += car.slide * seconds * std::cos(car.yaw);
    pose.z += car.slide * seconds * std::sin(car.yaw);
    pose.yaw += turn;

    auto slide = car.slide * cosine - car.speed * sine;
    auto spinLoss = (2.12 + 2.04 * std::abs(car.spin)) * grip;

    car.speed = car.speed * cosine + car.slide * sine;
    car.slide = movedTowards(slide, 0.0, seconds * 9.1 * grip);
    car.spin = movedTowards(car.spin, 0.0, seconds * spinLoss);

    return pose;
}

void place(Car& car, const CarPose& pose)
{
    car.x = pose.x;
    car.z = pose.z;
    car.yaw = wrappedAngle(pose.yaw);
}

struct Surroundings
{
    const CollisionWorld& world;
    std::span<Body> bodies;
};

// The world must leave room for the car at `target`.
void moveAgainstBodies(Car& car,
                       const CarPose& target,
                       const Surroundings& surroundings,
                       double seconds)
{
    auto touch = firstTouch(bodyOf(car), target, surroundings.bodies);

    if (!touch)
    {
        place(car, target);
        return;
    }

    auto turnRate = (target.yaw - car.yaw) / seconds;
    auto lastClear = poseBetween(car.pose(), target, touch->clearShare);

    if (canPlaceCar(surroundings.world, lastClear))
        place(car, lastClear);

    collide(
        car, surroundings.bodies[touch->index], touch->contact, turnRate, seconds);
}

void moveAgainstWorld(Car& car,
                      const CarPose& target,
                      const Surroundings& surroundings,
                      double seconds)
{
    auto& world = surroundings.world;

    if (canPlaceCar(world, target))
    {
        moveAgainstBodies(car, target, surroundings, seconds);
        return;
    }

    auto start = car.pose();
    auto contact = firstContact(world, start, target);
    collide(car, contact, (target.yaw - start.yaw) / seconds, seconds);

    if (std::abs(car.speed) <= 0.08 && std::abs(car.slide) <= 0.09)
        return;

    auto distance = distanceToClear(contact, start, target);
    auto cleared = CarPose {target.x + distance * contact.normal.x,
                            target.z + distance * contact.normal.z,
                            target.yaw};

    if (canPlaceCar(world, cleared))
        moveAgainstBodies(car, cleared, surroundings, seconds);
}

void ageLastHit(Car& car, double seconds)
{
    car.secondsWithoutPedals = std::max(0.0, car.secondsWithoutPedals - seconds);

    if (car.lastHit)
        car.lastHit->secondsAgo += seconds;
}

void advanceStep(Car& car,
                 const DriverInput& input,
                 const RoadConditions& road,
                 const Surroundings* surroundings,
                 double seconds)
{
    ageLastHit(car, seconds);

    if (surroundings)
        separate(car, surroundings->bodies, surroundings->world, seconds);

    auto pedals = Pedals {input, car.speed};
    auto newSpeed = nextSpeed(car, pedals, input.handbrake, road.grip(), seconds);

    if (pedals.back && car.speed > 0.0 && newSpeed == 0.0)
        car.secondsUntilReverse = restBeforeReverse;

    car.secondsUntilReverse =
        pedals.back ? std::max(0.0, car.secondsUntilReverse - seconds) : 0.0;

    car.wheelAngle = nextWheelAngle(car, input.steering, seconds);

    auto distance = seconds * (car.speed + newSpeed) / 2.0;

    if (distance == 0.0 && !isSkidding(car))
    {
        car.speed = newSpeed;
        return;
    }

    auto turn = yawChange(car, input, road, pedals.braking, distance, seconds);
    auto target = movedAlongPath(car.pose(), distance, turn);
    car.speed = newSpeed;

    if (isSkidding(car))
        target = skidded(car, target, road.grip(), seconds);

    if (surroundings)
        moveAgainstWorld(car, target, *surroundings, seconds);
    else
        place(car, target);
}

void advanceInSteps(Car& car,
                    const DriverInput& input,
                    const RoadConditions& road,
                    const Surroundings* surroundings,
                    double seconds)
{
    if (seconds <= 0.0)
        return;

    auto numSteps = (int) std::ceil(seconds * stepsPerSecond);

    for (auto step = 0; step < numSteps; ++step)
        advanceStep(car, input, road, surroundings, seconds / numSteps);
}
} // namespace

double RoadConditions::grip() const
{
    auto rainfall = std::clamp(rain, 0.0, 1.0);
    auto wettest = std::max(std::clamp(wetness, 0.0, 1.0), rainfall);

    return 1.0 - wettest * (stonePaving ? 0.172 : 0.124) - 0.024 * rainfall;
}

void Car::advance(const DriverInput& input,
                  const RoadConditions& road,
                  double seconds)
{
    advanceInSteps(*this, input, road, nullptr, seconds);
}

void Car::advance(const DriverInput& input,
                  const RoadConditions& road,
                  const CollisionWorld& world,
                  double seconds)
{
    advance(input, road, world, {}, seconds);
}

void Car::advance(const DriverInput& input,
                  const RoadConditions& road,
                  const CollisionWorld& world,
                  std::span<Body> bodies,
                  double seconds)
{
    auto surroundings = Surroundings {world, bodies};
    advanceInSteps(*this, input, road, &surroundings, seconds);
}
} // namespace blendiny::Movement
