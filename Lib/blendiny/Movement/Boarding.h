#pragma once

#include "Car.h"
#include "StandingPlace.h"

#include <optional>
#include <span>

namespace blendiny::Movement
{
// The streets a car can appear on. Keeps no reference to the tiles it is built
// from.
class PickupStreets
{
public:
    // How far from the walker a street is looked for, in metres.
    static constexpr auto reach = 170.0;

    explicit PickupStreets(eacp::Span<const World::Tile> tiles);

    // Where a car can wait for the walker: in a lane, facing the way it runs, clear
    // of buildings, parked bodies and moving cars, and of the walker where possible.
    // `yaw` is where the walker looks, which picks the side of a two-way street.
    std::optional<CarPose>
        findPlaceForCar(const CollisionWorld& world,
                        PlanVector walker,
                        double yaw,
                        std::span<const Body> movingCars = {}) const;

private:
    eacp::Vector<World::StreetSegment> streets;
};

// Only a car at rest can be left. Hold the handbrake until it is.
bool canLeave(const Car& car);

// Where the driver stands after getting out: beside the car, off the road if
// possible. When both sides are blocked it is the nearest place to the car's middle,
// which can be inside the car. Nothing while the car moves, or with no such place.
// Never in the way of a moving car.
std::optional<StandingPlace> findWayOut(const CollisionWorld& world,
                                        const Car& car,
                                        std::span<const Body> movingCars = {});
} // namespace blendiny::Movement
