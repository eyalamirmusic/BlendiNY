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
constexpr auto narrowestTakeOffFov = eacp::Maths::radians(69.f);
constexpr auto landingFov = eacp::Maths::radians(67.f);
constexpr auto landingPitch = 0.093f;
constexpr auto eyeAboveFeet = (float) Movement::Walker::eyeAboveFeet;

// With the eye lower than this above the terrain, something may be overhead.
constexpr auto lowestOpenTakeOff = 0.92f;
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

    resetsViewOnLanding = false;
    startLanding();
}

void Player::fly()
{
    if (isWalking() || isWaitingToLand)
        takeOff();
}

void Player::flyFrom(const FlyingCamera& newCamera)
{
    isWaitingToLand = false;
    walker.reset();
    flight = {};
    camera = newCamera;
}

void Player::standAt(Movement::PlanVector position, float yaw, float pitch)
{
    isWaitingToLand = false;
    ignoresHeldJump = true;
    walker.emplace(*world, position);
    camera.setDirection(yaw, pitch);
    camera.setVerticalFov(landingFov);
    moveCameraToEye();
}

void Player::update(const PlayerInput& input, Movement::Crowd* crowd)
{
    ignoresHeldJump = ignoresHeldJump && input.jump;
    lookAndZoom(input);

    if (input.switchMode)
        switchMode();

    auto seconds = std::clamp(input.seconds, 0.f, longestFrame);

    camera.setDirection(camera.getYaw()
                            + input.turn * turnRadiansPerSecond * seconds,
                        camera.getPitch());

    if (isWalking())
        updateWalking(input, seconds, crowd);
    else if (!isWaitingToLand)
        flight.update(camera,
                      {.move = input.move, .fast = input.fast, .seconds = seconds},
                      getTerrain());
}

void Player::switchMode()
{
    if (isWalking() || isWaitingToLand)
    {
        takeOff();
        return;
    }

    ignoresHeldJump = true;
    resetsViewOnLanding = true;
    startLanding();
}

void Player::startLanding()
{
    if (world == nullptr)
        isWaitingToLand = true;
    else
        land();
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

    if (resetsViewOnLanding)
    {
        camera.setDirection(camera.getYaw(), landingPitch);
        camera.setVerticalFov(landingFov);
    }
}

void Player::takeOff()
{
    auto start = camera.getPosition();
    auto* terrain = getTerrain();
    auto groundHeight = [&]
    { return terrain ? terrain->heightAt({start.x, start.z}) : 0.f; };

    if (walker)
    {
        start.y = (float) walker->getFloorHeight() + eyeAboveFeet;

        auto place = start.y < groundHeight() + lowestOpenTakeOff
                         ? Movement::findStandingPlace(
                               *world, {start.x, start.z}, camera.getYaw())
                         : std::nullopt;

        if (place)
        {
            start.x = place->position.x;
            start.z = place->position.z;
        }
    }

    start.y = std::max(start.y, groundHeight() + eyeAboveFeet);
    camera.setPosition(start);
    camera.setVerticalFov(std::max(camera.getVerticalFov(), narrowestTakeOffFov));

    isWaitingToLand = false;
    walker.reset();
    flight.takeOff(camera, terrain);
}

void Player::lookAndZoom(const PlayerInput& input)
{
    if (input.look != Vec2 {})
        flight.keepPitch();

    camera.look(input.look);
    camera.zoomByWheel(input.zoomWheelPixels);
}

void Player::updateWalking(const PlayerInput& input,
                           float seconds,
                           Movement::Crowd* crowd)
{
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

const World::Terrain* Player::getTerrain() const
{
    return world ? &world->getTerrain() : nullptr;
}
} // namespace blendiny::View
