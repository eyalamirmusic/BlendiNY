#include <blendiny/Movement/Car.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;
using namespace blendiny;

namespace CarTests
{
using eacp::Maths::nearlyEqual;
using Movement::Car;
using Movement::DriverInput;
using Movement::RoadConditions;

constexpr auto frame = 1.0 / 120.0;
constexpr auto fullTurn = eacp::Maths::radians(360.0);

bool isWithin2Percent(double value, double expected)
{
    return nearlyEqual(value, expected, 0.02 * std::abs(expected));
}

void drive(Car& car,
           const DriverInput& input,
           double seconds,
           const RoadConditions& road = {},
           int framesPerSecond = 120)
{
    auto numFrames = std::lround(seconds * framesPerSecond);

    for (auto index = 0L; index < numFrames; ++index)
        car.advance(input, road, 1.0 / framesPerSecond);
}

template <typename Condition>
double secondsUntil(Car& car, const DriverInput& input, Condition&& isDone)
{
    auto seconds = 0.0;

    while (!isDone() && seconds < 60.0)
    {
        car.advance(input, {}, frame);
        seconds += frame;
    }

    return seconds;
}

double distanceBetween(const Car& a, const Car& b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

double secondsToStop(double speed, const DriverInput& input)
{
    auto car = Car {.speed = speed};
    return secondsUntil(car, input, [&] { return car.speed == 0.0; });
}

Car carAtSteadySpeed(const DriverInput& input)
{
    auto car = Car {};
    drive(car, input, 300.0);
    return car;
}

double rearAxleRadius(Car car, const DriverInput& input)
{
    auto leftmost = 1.0e9;
    auto rightmost = -1.0e9;

    for (auto index = 0; index < 120 * 90; ++index)
    {
        car.advance(input, {}, frame);
        auto rearX = car.x - Car::wheelbase / 2.0 * std::sin(car.yaw);
        leftmost = std::min(leftmost, rearX);
        rightmost = std::max(rightmost, rearX);
    }

    return (rightmost - leftmost) / 2.0;
}

auto tAcceleration = test("Car/reaches20MetresPerSecondIn5point6Seconds") = []
{
    auto car = Car {};
    auto seconds =
        secondsUntil(car, {.throttle = 1.0}, [&] { return car.speed >= 20.0; });

    check(isWithin2Percent(seconds, 5.6));
};

auto tTopSpeed = test("Car/holdsItsTopSpeeds") = []
{
    auto forwards = Car {};
    drive(forwards, {.throttle = 1.0}, 20.0);
    check(forwards.speed == 24.0);

    auto backwards = Car {};
    drive(backwards, {.brake = 1.0}, 5.0);
    check(backwards.speed == -6.7);
    check(backwards.z > 0.0);
};

auto tBraking = test("Car/stopsFromTopSpeedIn3SecondsAnd36Metres") = []
{
    auto car = Car {.speed = Car::maxSpeed};
    auto seconds =
        secondsUntil(car, {.brake = 1.0}, [&] { return car.speed == 0.0; });

    check(isWithin2Percent(seconds, 3.0));
    check(isWithin2Percent(-car.z, 36.0));
    check(car.x == 0.0);
};

auto tHandbrake = test("Car/handbrakeStopsHarderThanTheBrake") = []
{ check(isWithin2Percent(secondsToStop(20.0, {.handbrake = true}), 20.0 / 10.6)); };

auto tCoasting = test("Car/coastsToAStop") = []
{
    auto rate = std::sqrt(1.02 * 0.0046);
    auto expected = std::atan(20.0 * std::sqrt(0.0046 / 1.02)) / rate;

    check(isWithin2Percent(secondsToStop(20.0, {}), expected));
};

auto tReverse = test("Car/restsBeforeReversing") = []
{
    auto car = Car {.speed = 5.0};
    auto brake = DriverInput {.brake = 1.0};

    secondsUntil(car, brake, [&] { return car.speed == 0.0; });
    auto rest = secondsUntil(car, brake, [&] { return car.speed < 0.0; });
    check(nearlyEqual(rest, 0.32, 0.02));

    auto speedBefore = car.speed;
    drive(car, brake, 1.0);
    check(nearlyEqual(car.speed - speedBefore, -3.6, 0.001));
};

auto tThrottleInReverse = test("Car/throttleBrakesWhileReversing") = []
{
    auto car = Car {.speed = -6.0};
    drive(car, {.throttle = 1.0}, 0.5);

    check(nearlyEqual(car.speed, -6.0 + 0.5 * 7.9, 0.001));
};

auto tPartialPedals = test("Car/partialPedalsBlendWithCoasting") = []
{
    auto gas = Car {.speed = 10.0};
    gas.advance({.throttle = 0.5}, {}, frame);
    check(nearlyEqual((gas.speed - 10.0) / frame, 0.5 * 3.78 - 0.5 * 1.48, 0.0001));

    auto brake = Car {.speed = 10.0};
    brake.advance({.brake = 0.5}, {}, frame);
    check(nearlyEqual(
        (brake.speed - 10.0) / frame, -(0.5 * 7.9 + 0.5 * 1.48), 0.0001));

    auto reverse = Car {.speed = -1.0};
    reverse.advance({.brake = 0.5}, {}, frame);
    check(nearlyEqual(
        (reverse.speed + 1.0) / frame, -(0.5 * 3.6 - 0.5 * 1.0246 * 0.41), 0.0001));
};

auto tGrip = test("Car/wetRoadsHaveLessGrip") = []
{
    check(RoadConditions {}.grip() == 1.0);
    check(nearlyEqual(RoadConditions {.wetness = 1.0}.grip(), 0.876));
    check(nearlyEqual(RoadConditions {.rain = 1.0}.grip(), 0.852));
    check(nearlyEqual(RoadConditions {.wetness = 1.0, .stonePaving = true}.grip(),
                      0.828));

    auto car = Car {.speed = 20.0};
    drive(car, {.brake = 1.0}, 1.0, {.wetness = 1.0});
    check(nearlyEqual(car.speed, 20.0 - 7.9 * 0.876, 0.001));
};

auto tSteeringRate = test("Car/steeringReturnsFasterThanItTurns") = []
{
    auto car = Car {};
    drive(car, {.steering = 1.0}, 0.2);
    check(nearlyEqual(car.wheelAngle, 0.2 * 1.54, 0.0001));

    drive(car, {}, 0.1);
    check(nearlyEqual(car.wheelAngle, 0.2 * 1.54 - 0.1 * 2.72, 0.0001));

    drive(car, {.steering = -1.0}, 2.0);
    check(nearlyEqual(car.wheelAngle, -0.58, 0.0001));
};

auto tSteeringLimit = test("Car/steersLessAtSpeed") = []
{
    auto car = Car {.speed = Car::maxSpeed};
    drive(car, {.throttle = 1.0, .steering = 1.0}, 2.0);

    check(nearlyEqual(car.wheelAngle, 0.58 / 7.336, 0.0001));
};

auto tDirections = test("Car/steersLeftAndRight") = []
{
    auto left = Car {};
    drive(left, {.throttle = 1.0, .steering = 1.0}, 1.0);
    check(left.x < 0.0);
    check(left.z < 0.0);
    check(left.yaw < 0.0);

    auto right = Car {};
    drive(right, {.throttle = 1.0, .steering = -1.0}, 1.0);
    check(nearlyEqual(right.x, -left.x));
    check(nearlyEqual(right.z, left.z));
};

auto tTightestTurn = test("Car/tightestRadiusIs4point5Metres") = []
{
    auto creep = DriverInput {.throttle = 0.03, .steering = 1.0};

    check(isWithin2Percent(rearAxleRadius(carAtSteadySpeed(creep), creep), 4.5));
};

auto tFullCircle = test("Car/aFullCircleCloses") = []
{
    for (auto throttle: {0.1, 0.3, 1.0})
    {
        auto input = DriverInput {.throttle = throttle, .steering = 1.0};
        auto start = carAtSteadySpeed(input);
        auto turnPerSecond =
            start.speed * std::tan(start.wheelAngle) / Car::wheelbase;
        auto secondsPerCircle = fullTurn / turnPerSecond;

        auto car = start;
        car.advance(input, {}, secondsPerCircle / 2.0);
        check(distanceBetween(car, start) > 8.0);

        car.advance(input, {}, secondsPerCircle / 2.0);
        check(distanceBetween(car, start) < 0.001);
        check(nearlyEqual(car.yaw, start.yaw));
    }
};

auto tWetTurn = test("Car/wetRoadsWidenFastTurnsOnly") = []
{
    auto turnIn = [](double speed, const RoadConditions& road)
    {
        auto car = Car {.speed = speed, .wheelAngle = 0.1};
        car.advance({.throttle = 1.0, .steering = 1.0}, road, frame);
        return -car.yaw / (car.speed + speed);
    };

    auto wet = RoadConditions {.wetness = 1.0};
    check(turnIn(15.0, wet) < 0.98 * turnIn(15.0, {}));
    check(nearlyEqual(turnIn(5.0, wet), turnIn(5.0, {}), 1.0e-9));
};

auto tLane = test("Car/easesAlongTheLaneWhenNearlyAligned") = []
{
    auto yawAfterASecond = [](double yaw, const DriverInput& input)
    {
        auto car = Car {.yaw = yaw, .speed = 10.0};
        drive(car, input, 1.0, {.laneYaw = 0.0});
        return car.yaw;
    };

    check(nearlyEqual(yawAfterASecond(0.06, {}), 0.06 * std::exp(-2.85), 0.0001));
    check(yawAfterASecond(0.07, {}) == 0.07);
    check(yawAfterASecond(0.06, {.steering = -1.0}) > 0.06);
};

auto tFarFromOrigin = test("Car/movesTheSameFarFromTheOrigin") = []
{
    auto near = Car {};
    auto far = Car {.x = 3000.0, .z = -19000.0};
    auto creep = DriverInput {.throttle = 0.03, .steering = 0.5};
    drive(near, creep, 10.0);
    drive(far, creep, 10.0);

    check(nearlyEqual(far.x - 3000.0, near.x, 1.0e-6));
    check(nearlyEqual(far.z + 19000.0, near.z, 1.0e-6));
};

Car carAfterADrive(int framesPerSecond)
{
    auto car = Car {};
    auto stage = [&](const DriverInput& input, double seconds)
    { drive(car, input, seconds, {}, framesPerSecond); };

    stage({.throttle = 1.0}, 5.0);
    stage({.throttle = 0.4, .steering = 1.0}, 2.0);
    stage({.throttle = 1.0}, 3.0);
    stage({.brake = 0.5, .steering = -0.6}, 2.0);
    stage({.throttle = 0.7, .steering = -0.3}, 3.0);
    return car;
}

auto tFrameRate = test("Car/barelyDependsOnTheFrameRate") = []
{
    auto reference = carAfterADrive(3000);

    for (auto framesPerSecond: {30, 45, 60, 65, 90, 120})
    {
        auto car = carAfterADrive(framesPerSecond);
        check(distanceBetween(car, reference) < 0.3);
        check(nearlyEqual(car.yaw, reference.yaw, 0.002));
        check(nearlyEqual(car.speed, reference.speed, 0.01));
    }
};
} // namespace CarTests
