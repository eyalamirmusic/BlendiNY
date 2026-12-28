#include "Player.h"

#include <blendiny/Movement/StandingPlace.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <utility>

namespace blendiny::View
{
namespace
{
constexpr auto turnRadiansPerSecond = 1.58f;

FlyingCameraInput lookOnly(const Vec2& look)
{
    auto input = FlyingCameraInput {};
    input.look = look;
    return input;
}
} // namespace

Player::Player(const FlyingCamera& start)
    : camera(start)
{
}

void Player::setWorld(std::shared_ptr<const Movement::CollisionWorld> newWorld)
{
    world = std::move(newWorld);

    if (isWaitingToLand)
        land();
}

void Player::walk()
{
    if (isWalking())
        return;

    if (world == nullptr)
        isWaitingToLand = true;
    else
        land();
}

void Player::fly()
{
    isWaitingToLand = false;
    walker.reset();
}

void Player::flyFrom(const FlyingCamera& newCamera)
{
    fly();
    camera = newCamera;
}

void Player::standAt(Movement::PlanVector position, float yaw, float pitch)
{
    isWaitingToLand = false;
    ignoresHeldJump = true;
    walker.emplace(*world, position);
    camera.setDirection(yaw, pitch);
    moveCameraToEye();
}

void Player::update(const PlayerInput& input, Movement::Crowd* crowd)
{
    ignoresHeldJump = ignoresHeldJump && input.jump;

    if (input.switchMode)
    {
        if (isWalking() || isWaitingToLand)
            fly();
        else
            walk();
    }

    auto seconds = std::clamp(input.seconds, 0.f, longestFrame);

    camera.setDirection(camera.getYaw()
                            + input.turn * turnRadiansPerSecond * seconds,
                        camera.getPitch());

    if (isWalking())
        updateWalking(input, seconds, crowd);
    else if (isWaitingToLand)
        camera.update(lookOnly(input.look));
    else
        camera.update({.move = input.move,
                       .look = input.look,
                       .speedSteps = input.speedSteps,
                       .fast = input.fast,
                       .seconds = seconds});
}

void Player::land()
{
    isWaitingToLand = false;

    auto& above = camera.getPosition();
    auto place =
        Movement::findStandingPlace(*world, {above.x, above.z}, camera.getYaw());

    if (!place)
    {
        eacp::LOG("There is nowhere to stand near here, so flying goes on");
        return;
    }

    walker.emplace(*world,
                   Movement::PlanVector {place->position.x, place->position.z});
    moveCameraToEye();
}

void Player::updateWalking(const PlayerInput& input,
                           float seconds,
                           Movement::Crowd* crowd)
{
    camera.update(lookOnly(input.look));

    walker->update(*world,
                   {.forward = input.move.z,
                    .right = input.move.x,
                    .run = input.fast ? 1.0 : 0.0,
                    .jump = input.jump && !ignoresHeldJump,
                    .yaw = camera.getYaw()},
                   seconds,
                   crowd);

    moveCameraToEye();
}

void Player::moveCameraToEye()
{
    auto [x, z] = walker->getPosition().rounded();
    camera.setPosition({x, (float) walker->getEyeHeight(), z});
}
} // namespace blendiny::View
