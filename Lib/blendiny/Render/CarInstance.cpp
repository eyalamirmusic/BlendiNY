#include "CarInstance.h"

#include <cmath>

namespace blendiny::Render
{
using Traffic::Turn;

namespace
{
std::uint16_t packedAngle(float radians)
{
    return (std::uint16_t) std::lround(radians / CarAngles::radiansPerStep);
}

std::uint16_t stateOf(const Traffic::VehicleAppearance& car, CarLamps lamps)
{
    auto state = (unsigned) car.kind.shell & CarState::shellBits;

    if (car.kind.model == Traffic::VehicleModel::Taxi)
        state |= CarState::isTaxi;

    if (lamps == CarLamps::On)
        state |= CarState::lampsAreOn;

    if (car.isBraking)
        state |= CarState::isBraking;

    if (car.indicator == Turn::Left)
        state |= CarState::indicatesLeft;

    if (car.indicator == Turn::Right)
        state |= CarState::indicatesRight;

    return (std::uint16_t) state;
}
} // namespace

CarInstance CarInstance::from(const Traffic::VehicleAppearance& car, CarLamps lamps)
{
    constexpr auto opaque = std::uint8_t {255};
    constexpr auto halfTurnsPerRadian = std::numbers::inv_pi_v<float>;
    const auto heading = std::atan2(car.forward.x, -car.forward.z);
    const auto& paint = car.kind.paint;

    return {.position = {car.position.x, car.height, car.position.z},
            .anglesAndState = {{packedAngle(heading),
                                packedAngle(car.pitch),
                                packedAngle(car.wheelTurn),
                                stateOf(car, lamps)}},
            .paint = {{paint.red, paint.green, paint.blue, opaque}},
            .steeringAndRoll = eacp::GPU::SNorm16x2::from(
                car.steering * halfTurnsPerRadian, car.roll * halfTurnsPerRadian)};
}

CarInstance CarInstance::movedTo(const Traffic::RoadPose& pose,
                                 const Traffic::RoadSlope& slope) const
{
    auto moved = *this;
    moved.position = {pose.position.x, slope.height, pose.position.z};

    auto& angles = moved.anglesAndState.values;
    angles[CarAngles::heading] =
        packedAngle(std::atan2(pose.direction.x, -pose.direction.z));
    angles[CarAngles::pitch] = packedAngle(slope.pitch);
    return moved;
}
} // namespace blendiny::Render
