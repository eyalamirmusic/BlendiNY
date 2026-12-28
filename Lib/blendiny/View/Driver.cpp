#include "Driver.h"

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::View
{
using Movement::Body;
using Movement::PlanVector;

namespace
{
// Closer to the car's middle than this is inside it.
constexpr auto closestWayOut = 1.35;

constexpr auto carHeightLookedAt = 0.94;

// Half the car's diagonal and the farthest it moves in Player::longestFrame.
constexpr auto reachInLongestFrame = 2.7 + 2.6;

PlanVector planPosition(const Player& player)
{
    auto& eye = player.getCamera().getPosition();
    return {eye.x, eye.z};
}

bool isPushed(const Body& before, const Body& after)
{
    return before.velocity.x != after.velocity.x
           || before.velocity.z != after.velocity.z || before.spin != after.spin
           || before.pose.x != after.pose.x || before.pose.z != after.pose.z;
}
} // namespace

void Driver::setWorld(std::shared_ptr<const Movement::CollisionWorld> newWorld,
                      std::shared_ptr<const Movement::PickupStreets> newStreets)
{
    world = std::move(newWorld);
    streets = std::move(newStreets);
}

void Driver::update(Player& player,
                    const DriverControls& controls,
                    std::span<const Body> movingCars)
{
    auto wasDriving = driving;
    pushed.clear();

    if (controls.getInOrOut)
    {
        if (driving)
            stoppingToGetOut = true;
        else
            getIn(player, movingCars);
    }

    if (wasDriving)
    {
        drive(controls, movingCars);

        if (stoppingToGetOut && Movement::canLeave(ride->car))
            getOut(player, movingCars);
    }
    else if (!driving && ride && distanceToCar(player) > parkedCarReach)
        ride.reset();
}

void Driver::getIn(const Player& player, std::span<const Body> movingCars)
{
    if (driving)
        return;

    if (!player.isWalking() || world == nullptr || streets == nullptr)
    {
        eacp::LOG("Only someone on foot can get into a car");
        return;
    }

    if (ride && distanceToCar(player) < returnReach)
        ride->camera.snapTo(*world, ride->car.pose());
    else
    {
        auto pose = streets->findPlaceForCar(
            *world, planPosition(player), player.getCamera().getYaw(), movingCars);

        if (!pose)
        {
            eacp::LOG("There is no clear lane within ",
                      Movement::PickupStreets::reach,
                      " m for a car, so walking goes on");
            return;
        }

        auto car = Movement::Car {};
        car.x = pose->x;
        car.z = pose->z;
        car.yaw = pose->yaw;
        ride.emplace(Ride {.car = car, .camera = CarCamera {*world, *pose}});
    }

    ride->lookingBack = false;
    driving = true;
    stoppingToGetOut = false;
}

void Driver::setView(CarView newView)
{
    if (!ride)
        return;

    ride->camera.setView(newView);
    ride->camera.snapTo(*world, ride->car.pose(), ride->car.speed);
}

bool Driver::isCarVisible() const
{
    if (!ride)
        return false;

    return !driving || ride->lookingBack
           || ride->camera.getView() != CarView::Driver;
}

CameraPose Driver::getPose(const Player& player) const
{
    return driving ? ride->camera.getPose() : player.getCamera().getPose();
}

double Driver::distanceToCar(const Player& player) const
{
    auto [x, z] = planPosition(player);
    return std::hypot(ride->car.x - x, ride->car.z - z);
}

eacp::Vector<Body> Driver::bodiesInReach(std::span<const Body> movingCars) const
{
    auto middle = PlanVector {ride->car.x, ride->car.z};
    auto bodies = world->getParkedBodies().near(middle, reachInLongestFrame);
    bodies.addFrom(world->getPosts().near(middle, reachInLongestFrame));

    for (auto& other: movingCars)
    {
        auto distance = std::hypot(other.pose.x - middle.x, other.pose.z - middle.z);

        if (distance
            < reachInLongestFrame + std::hypot(other.halfLength, other.halfWidth))
            bodies.add(other);
    }

    return bodies;
}

void Driver::drive(const DriverControls& controls, std::span<const Body> movingCars)
{
    auto& [car, camera, lookingBack] = *ride;
    auto seconds = std::clamp(controls.seconds, 0.0, (double) Player::longestFrame);
    auto pedals = stoppingToGetOut ? 0.0 : controls.pedals;
    auto bodies = bodiesInReach(movingCars);
    auto bodiesBefore = bodies;

    car.advance({.throttle = std::clamp(pedals, 0.0, 1.0),
                 .brake = std::clamp(-pedals, 0.0, 1.0),
                 .steering = -std::clamp(controls.steering, -1.0, 1.0),
                 .handbrake = controls.handbrake || stoppingToGetOut},
                {},
                *world,
                std::span {bodies},
                seconds);

    for (auto index = 0; index < bodies.size(); ++index)
        if (isPushed(bodiesBefore[index], bodies[index]))
            pushed.add(bodies[index]);

    if (controls.showNextView)
        camera.showNextView();

    lookingBack = controls.lookBack;
    camera.update(*world,
                  {.car = car.pose(),
                   .speed = car.speed,
                   .look = controls.look,
                   .lookBack = controls.lookBack,
                   .seconds = seconds});
}

void Driver::getOut(Player& player, std::span<const Body> movingCars)
{
    stoppingToGetOut = false;

    auto& car = ride->car;
    auto place = Movement::findWayOut(*world, car, movingCars);

    if (!place)
    {
        eacp::LOG("There is nowhere to stand near the car, so driving goes on");
        return;
    }

    auto x = car.x - place->position.x;
    auto z = car.z - place->position.z;
    auto distance = std::hypot(x, z);
    auto position = PlanVector {place->position.x, place->position.z};

    driving = false;

    if (distance > closestWayOut)
        player.standAt(position,
                       (float) std::atan2(x, -z),
                       (float) -std::atan2(carHeightLookedAt, distance));
    else
    {
        player.standAt(position, (float) car.yaw, 0.f);
        ride.reset();
    }
}
} // namespace blendiny::View
