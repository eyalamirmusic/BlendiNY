#include "CarBody.h"

#include <blendiny/Movement/PlanAxes.h>

#include <cmath>
#include <numbers>

using namespace blendiny;

namespace
{
// The shell whose axles and sides are nearest to those of the car's physics.
constexpr auto kind =
    Traffic::VehicleKind {.model = Traffic::VehicleModel::SportsSaloon,
                          .shell = Traffic::VehicleShell::SportsSaloon,
                          .paint = Traffic::paintFromHex(0x8a2a2a)};
} // namespace

Render::CarInstance CarBody::follow(const Movement::Car& car,
                                    const View::CarStance& stance)
{
    auto pose = car.pose();
    rollWheelsTo(pose);

    auto appearance = Traffic::VehicleAppearance {
        .kind = kind,
        .position = car.position(),
        .height = (float) stance.height,
        .forward = Movement::PlanAxes {pose.yaw}.forward.rounded(),
        .pitch = (float) stance.pitch,
        .wheelTurn = (float) wheelTurn,
        .steering = (float) car.wheelAngle,
        .roll = (float) stance.roll};

    return Render::CarInstance::from(appearance, Render::CarLamps::On);
}

void CarBody::rollWheelsTo(const Movement::CarPose& pose)
{
    // Further than it can drive in a frame.
    constexpr auto metresOfAJump = 3.0;
    constexpr auto fullTurn = 2.0 * std::numbers::pi;

    if (lastPose)
    {
        auto way = Movement::PlanVector {pose.x - lastPose->x, pose.z - lastPose->z};
        auto metres = Movement::PlanAxes {pose.yaw}.alongOf(way);

        if (std::abs(metres) < metresOfAJump)
            wheelTurn += metres / Traffic::sizeOf(kind.shell).wheelRadius;
    }

    wheelTurn -= fullTurn * std::floor(wheelTurn / fullTurn);
    lastPose = pose;
}
