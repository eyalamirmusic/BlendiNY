#include "Walker.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Movement
{
namespace
{
constexpr auto jumpSpeed = 4.36;
constexpr auto gravity = 14.4;
constexpr auto longestJumpSeconds = 1.32;

constexpr auto airAcceleration = 9.6;
constexpr auto airSlowingRate = 0.75;

constexpr auto floorFollowingRate = 18.0;

constexpr auto bobHeight = 0.011;
constexpr auto bobRadiansPerMetre = 4.7;

constexpr auto landingDip = 0.043;
constexpr auto landingSeconds = 0.18;

double pushLength(const WalkerInput& input)
{
    return std::hypot(input.forward, input.right);
}

PlanVector wantedVelocity(const WalkerInput& input)
{
    auto fullSpeed =
        Walker::walkSpeed + (Walker::runSpeed - Walker::walkSpeed) * input.run;
    auto speed = fullSpeed / std::max(1.0, pushLength(input));
    auto sine = std::sin(input.yaw);
    auto cosine = std::cos(input.yaw);

    return {speed * (sine * input.forward + cosine * input.right),
            speed * (sine * input.right - cosine * input.forward)};
}
} // namespace

Walker::Walker(const CollisionWorld& world, PlanVector start)
    : position(start)
    , floor(world.floorHeight(start.rounded()))
{
}

void Walker::update(const CollisionWorld& world,
                    const WalkerInput& input,
                    double seconds,
                    Crowd* crowd)
{
    if (seconds <= 0.0)
        return;

    auto velocity = wantedVelocity(input);
    auto jumpPressed = input.jump && !jumpWasHeld;
    jumpWasHeld = input.jump;

    if (!jump)
    {
        landing = std::max(0.0, landing - seconds / landingSeconds);

        if (jumpPressed)
        {
            jump = Jump {velocity, floor, jumpSpeed};
            landing = 0.0;
        }
    }

    if (jump)
    {
        jump->steer(velocity, pushLength(input) > 0.0, seconds);
        jump->fall(seconds);
        velocity = jump->velocity;
    }

    move(world, {velocity.x * seconds, velocity.z * seconds}, seconds, crowd);
    followFloor(world, seconds);
}

double Walker::getEyeHeight() const
{
    if (jump)
        return jump->feet + eyeAboveFeet;

    auto dip = landingDip * landing * std::sin(std::numbers::pi * landing);
    auto bob = bobHeight * std::sin(bobRadiansPerMetre * distanceWalked);

    return floor + eyeAboveFeet - dip + bob;
}

void Walker::Jump::steer(PlanVector wantedVelocity, bool hasInput, double duration)
{
    auto changeX = wantedVelocity.x - velocity.x;
    auto changeZ = wantedVelocity.z - velocity.z;
    auto portion = 1.0 - std::exp(-airSlowingRate * duration);

    if (hasInput)
    {
        auto change = std::hypot(changeX, changeZ);
        auto allowed = airAcceleration * duration;
        portion = change > allowed ? allowed / change : 1.0;
    }

    velocity.x += changeX * portion;
    velocity.z += changeZ * portion;
}

void Walker::Jump::fall(double duration)
{
    feet += duration * (verticalSpeed - 0.5 * gravity * duration);
    verticalSpeed -= gravity * duration;
    seconds += duration;
}

void Walker::move(const CollisionWorld& world,
                  PlanVector distance,
                  double seconds,
                  Crowd* crowd)
{
    auto length = std::hypot(distance.x, distance.z);
    auto numSteps = (int) std::ceil(length / CollisionWorld::longestStep);

    for (auto index = 0; index < numSteps; ++index)
    {
        auto next = world.translate(
            position, {distance.x / numSteps, distance.z / numSteps}, (float) floor);

        if (crowd != nullptr)
            next = crowd->walkInto(world,
                                   {.from = position,
                                    .to = next,
                                    .seconds = seconds / numSteps,
                                    .feet = (float) floor});

        distanceWalked += std::hypot(next.x - position.x, next.z - position.z);
        position = next;
    }
}

void Walker::followFloor(const CollisionWorld& world, double seconds)
{
    auto target = (double) world.floorHeight(position.rounded());

    if (!jump)
    {
        floor += (target - floor) * (1.0 - std::exp(-floorFollowingRate * seconds));
        return;
    }

    floor = target;

    if (jump->feet <= floor || jump->seconds > longestJumpSeconds)
    {
        jump.reset();
        landing = 1.0;
    }
}
} // namespace blendiny::Movement
