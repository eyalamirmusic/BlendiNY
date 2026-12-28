#pragma once

#include <blendiny/Traffic/VehicleAppearance.h>

#include <eacp/Core/Maths/Maths.h>
#include <eacp/GPU/Codegen/PackedVertex.h>

#include <numbers>

namespace blendiny::Render
{
using eacp::Maths::Vec3;

enum class CarLamps
{
    // For parked cars.
    Off,
    On
};

// One car as the GPU reads it. Moving and parked cars are alike.
struct CarInstance
{
    static CarInstance from(const Traffic::VehicleAppearance& car, CarLamps lamps);

    // The same car, standing somewhere else on the road.
    CarInstance movedTo(const Traffic::RoadPose& pose,
                        const Traffic::RoadSlope& slope) const;

    // World metres. The middle of the car, where its tyres touch the road.
    Vec3 position;

    // The angles that CarAngles names, in 1/65536 of a full turn, then CarState.
    eacp::GPU::UInt16x4 anglesAndState;

    // sRGB; alpha is unused.
    eacp::GPU::UNorm8x4 paint;

    // As in VehicleAppearance, in half turns.
    eacp::GPU::SNorm16x2 steeringAndRoll;
};

static_assert(sizeof(CarInstance) == 28);

// The fourth value of CarInstance::anglesAndState: the shell's number in the
// lowest bits, then these.
namespace CarState
{
constexpr auto shellBits = 0xfu;
constexpr auto isTaxi = 1u << 4;
constexpr auto lampsAreOn = 1u << 5;
constexpr auto isBraking = 1u << 6;
constexpr auto indicatesLeft = 1u << 7;
constexpr auto indicatesRight = 1u << 8;
} // namespace CarState

// Which of CarInstance::anglesAndState is which.
namespace CarAngles
{
// From north, growing towards the east.
constexpr auto heading = 0;

// Grows as the front rises.
constexpr auto pitch = 1;

constexpr auto wheelTurn = 2;

constexpr auto radiansPerStep = 2.f * std::numbers::pi_v<float> / 65536.f;
} // namespace CarAngles
} // namespace blendiny::Render
