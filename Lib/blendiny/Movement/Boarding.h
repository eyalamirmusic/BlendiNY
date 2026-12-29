#pragma once

#include "Car.h"
#include "PlanGrid.h"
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

    static constexpr auto reachFromTheAir = 196.0;

    explicit PickupStreets(eacp::Span<const World::Tile> tiles);

    // Where a car can wait for the walker: in a lane, facing the way it runs, clear
    // of buildings, parked bodies and moving cars, and of the walker where possible.
    // `yaw` is where the walker looks, which picks the side of a two-way street.
    std::optional<CarPose>
        findPlaceForCar(const CollisionWorld& world,
                        PlanVector walker,
                        double yaw,
                        std::span<const Body> movingCars = {}) const;

    // The same for someone flying over `point`, whom the car need not avoid.
    std::optional<CarPose>
        findPlaceFromTheAir(const CollisionWorld& world,
                            PlanVector point,
                            double yaw,
                            std::span<const Body> movingCars = {}) const;

    // The yaw of the street a car is on, the way the car faces even against one-way
    // traffic. Nothing off the streets, or when the nearest one leads elsewhere.
    std::optional<double> yawAlongStreet(const CarPose& car) const;

private:
    struct PlacedStreet
    {
        PlanVector centre() const;
        double reach() const;

        World::StreetSegment segment;
    };

    std::optional<CarPose> findLane(const CollisionWorld& world,
                                    PlanVector from,
                                    double yaw,
                                    double farthest,
                                    std::span<const Body> movingCars) const;

    eacp::Vector<World::StreetSegment> streets;
    PlanGrid<PlacedStreet> placedStreets;
    double widestHalfWidth = 0.0;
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
