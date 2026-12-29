#include "Flight.h"

#include <algorithm>
#include <cmath>

namespace blendiny::View
{
namespace
{
constexpr auto slowestFlight = 11.f;
constexpr auto fastestFlight = 93.f;
constexpr auto speedPerMetreOfHeight = 0.19f;
constexpr auto boostSpeed = 146.f;
constexpr auto boostRate = 12.f;

constexpr auto climbSeconds = 0.94f;
constexpr auto climbAboveGround = 112.f;
constexpr auto shortestClimb = 2.f;
constexpr auto pitchAfterClimb = -0.46f;

constexpr auto lowestAboveGround = 1.4f;
constexpr auto highestAltitude = 2300.f;
constexpr auto westernLimit = -6400.f;
constexpr auto easternLimit = 5500.f;
constexpr auto northernLimit = -22400.f;
constexpr auto southernLimit = 11100.f;

float groundBelow(const Vec3& position, const World::Terrain* terrain)
{
    return terrain ? terrain->heightAt({position.x, position.z}) : 0.f;
}

float cruisingSpeed(float heightAboveGround)
{
    return std::clamp(slowestFlight
                          + std::max(0.f, heightAboveGround) * speedPerMetreOfHeight,
                      slowestFlight,
                      fastestFlight);
}
} // namespace

void Flight::takeOff(const FlyingCamera& camera, const World::Terrain* terrain)
{
    auto& start = camera.getPosition();

    boost = 0.f;
    climb =
        Climb {.startHeight = start.y,
               .endHeight = std::max(start.y + shortestClimb,
                                     groundBelow(start, terrain) + climbAboveGround),
               .startPitch = camera.getPitch(),
               .endPitch = std::min(camera.getPitch(), pitchAfterClimb)};
}

void Flight::keepPitch()
{
    if (climb)
        climb->tilts = false;
}

void Flight::update(FlyingCamera& camera,
                    const FlightInput& input,
                    const World::Terrain* terrain)
{
    if (climb)
        climbOn(camera, input);

    auto position = camera.getPosition();
    auto height = position.y - groundBelow(position, terrain);

    boost += ((input.fast ? 1.f : 0.f) - boost)
             * (1.f - std::exp(-input.seconds * boostRate));

    auto distance = (cruisingSpeed(height) + boost * boostSpeed) * input.seconds;
    auto push = std::max(1.f, std::hypot(input.move.x, input.move.z));
    auto right = input.move.x / push * distance;
    auto forward = input.move.z / push * distance;
    auto sine = std::sin(camera.getYaw());
    auto cosine = std::cos(camera.getYaw());

    position.x += sine * forward + cosine * right;
    position.z += sine * right - cosine * forward;
    position.y =
        std::clamp(position.y + std::clamp(input.move.y, -1.f, 1.f) * distance,
                   groundBelow(position, terrain) + lowestAboveGround,
                   highestAltitude);
    position.x = std::clamp(position.x, westernLimit, easternLimit);
    position.z = std::clamp(position.z, northernLimit, southernLimit);

    camera.setPosition(position);
}

void Flight::climbOn(FlyingCamera& camera, const FlightInput& input)
{
    climb->progress = std::min(1.f, climb->progress + input.seconds / climbSeconds);

    auto progress = climb->progress;
    auto eased = progress * progress * (3.f - 2.f * progress);
    auto position = camera.getPosition();

    position.y = std::lerp(climb->startHeight, climb->endHeight, eased);
    camera.setPosition(position);

    if (climb->tilts)
        camera.setDirection(camera.getYaw(),
                            std::lerp(climb->startPitch, climb->endPitch, eased));

    if (progress == 1.f || input.move.y < 0.f)
        climb.reset();
}
} // namespace blendiny::View
