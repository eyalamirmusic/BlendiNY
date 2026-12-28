#include "CarBody.h"

#include <NanoTest/NanoTest.h>

#include <cmath>

using namespace nano;
using namespace blendiny;

namespace CarBodyTests
{
namespace
{
constexpr auto wheelRadius = 0.331;

double wheelTurnOf(const Render::CarInstance& car)
{
    using namespace Render::CarAngles;
    return car.anglesAndState.values[wheelTurn] * (double) radiansPerStep;
}

double steeringOf(const Render::CarInstance& car)
{
    constexpr auto largest = 32767.0;
    return car.steeringAndRoll.values[0] / largest * std::numbers::pi;
}
} // namespace

auto tCarBodyWheels = test("CarBody/wheelsTurnWithTheDistanceForTheirRadius") = []
{
    auto body = CarBody {};
    auto car = Movement::Car {.x = 3.0, .z = -20.0, .yaw = 0.7};
    check(wheelTurnOf(body.follow(car, {})) == 0.0);

    constexpr auto numSteps = 10;
    constexpr auto step = 0.05;

    for (auto i = 0; i < numSteps; ++i)
    {
        car.x += step * std::sin(car.yaw);
        car.z -= step * std::cos(car.yaw);
        body.follow(car, {});
    }

    auto turn = numSteps * step / wheelRadius;
    check(std::abs(wheelTurnOf(body.follow(car, {})) - turn) < 0.001);

    car.x -= step * std::sin(car.yaw);
    car.z += step * std::cos(car.yaw);
    auto turnedBack = turn - step / wheelRadius;
    check(std::abs(wheelTurnOf(body.follow(car, {})) - turnedBack) < 0.001);
};

auto tCarBodyJump = test("CarBody/aJumpOrANewCarTurnsNoWheels") = []
{
    auto body = CarBody {};
    auto car = Movement::Car {};
    body.follow(car, {});

    car.z -= 100.0;
    check(wheelTurnOf(body.follow(car, {})) == 0.0);

    body.takeAway();
    car.z -= 1.0;
    check(wheelTurnOf(body.follow(car, {})) == 0.0);
};

auto tCarBodySteering = test("CarBody/frontWheelsFollowTheCarsSteering") = []
{
    auto body = CarBody {};

    for (auto angle: {-0.4, 0.0, 0.58})
    {
        auto car = Movement::Car {.wheelAngle = angle};
        check(std::abs(steeringOf(body.follow(car, {})) - angle) < 0.001);
    }
};
} // namespace CarBodyTests
