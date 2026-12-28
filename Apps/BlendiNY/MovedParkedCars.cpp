#include "MovedParkedCars.h"
#include "TrafficBodies.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace blendiny;
using Movement::Body;
using MovedBody = Movement::ParkedBodies::MovedBody;

namespace
{
bool isStill(const Body& body)
{
    return body.velocity.x == 0.0 && body.velocity.z == 0.0 && body.spin == 0.0;
}

bool isInPlaceOf(const Body& other, const Body& parkingPlace)
{
    constexpr auto longestReach = 10.0;

    return std::abs(other.pose.x - parkingPlace.pose.x) < longestReach
           && std::abs(other.pose.z - parkingPlace.pose.z) < longestReach
           && Movement::contactBetween(other, parkingPlace).has_value();
}
} // namespace

MovedParkedCars::MovedParkedCars(std::shared_ptr<const LoadedCity> cityToUse)
    : city(std::move(cityToUse))
{
}

bool MovedParkedCars::update(const Movement::CollisionWorld& world)
{
    auto& parked = world.getParkedBodies();

    if (std::exchange(changesSeen, parked.changeCount()) == parked.changeCount())
        return false;

    numbers.clear();
    cars.clear();
    obstacles.clear();

    for (auto& [body, parkingPlace]: parked.getMoved())
    {
        auto number = parkedCarNumberOf(body);
        auto obstacle = obstacleOf(body, world.getTerrain());
        auto pose = Traffic::RoadPose {obstacle.position, obstacle.forward};

        numbers.add(number);
        cars.add(city->getParkedCar(number).movedTo(
            pose, Traffic::roadSlopeAt(world.getTerrain(), pose)));
        obstacles.add(obstacle);
    }

    return true;
}

bool isInParkingPlace(const Body& body, const Movement::CollisionWorld& world)
{
    return std::ranges::any_of(world.getParkedBodies().getMoved(),
                               [&](const MovedBody& car)
                               { return isInPlaceOf(body, car.parkingPlace); });
}

void putBackUnseen(Movement::CollisionWorld& world,
                   std::span<const Body> movingCars,
                   const Sight& sight)
{
    auto& parked = world.getParkedBodies();
    auto leaving = eacp::Vector<MovedBody> {};
    auto staying = eacp::Vector<Body> {};

    for (auto& car: parked.getMoved())
    {
        auto canLeave = isStill(car.body)
                        && !sight.canSee(car.body, world.getTerrain())
                        && !sight.canSee(car.parkingPlace, world.getTerrain());

        if (canLeave)
            leaving.add(car);
        else
            staying.add(car.body);
    }

    if (leaving.empty())
        return;

    staying.addFrom(movingCars);

    // One that has to stay can be in the place of another.
    for (auto index = 0; index < staying.size(); ++index)
    {
        auto blocker = staying[index];
        auto isBlocked = [&](const MovedBody& car)
        { return isInPlaceOf(blocker, car.parkingPlace); };

        for (auto& car: leaving)
            if (isBlocked(car))
                staying.add(car.body);

        leaving.eraseIf(isBlocked);
    }

    for (auto& car: leaving)
        parked.putBack(car.body.id);
}
