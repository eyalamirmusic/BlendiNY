#pragma once

#include "LoadedCity.h"
#include "Sight.h"

#include <blendiny/Traffic/PlayerCar.h>

#include <memory>
#include <span>

// The parked cars that hits have moved out of their places, as the traffic meets
// them and as they are drawn. Main thread only.
class MovedParkedCars
{
public:
    explicit MovedParkedCars(std::shared_ptr<const LoadedCity> cityToUse);

    // Looks at where they are now, and says whether that has changed.
    bool update(const blendiny::Movement::CollisionWorld& world);

    // For CarRenderer::setMissingParkedCars(). Those cars are among getCars().
    const eacp::Vector<int>& getNumbers() const { return numbers; }

    const eacp::Vector<blendiny::Render::CarInstance>& getCars() const
    {
        return cars;
    }

    // For Traffic::setObstacles().
    const eacp::Vector<blendiny::Traffic::PlayerCar>& getObstacles() const
    {
        return obstacles;
    }

private:
    std::shared_ptr<const LoadedCity> city;
    int changesSeen = 0;

    eacp::Vector<int> numbers;
    eacp::Vector<blendiny::Render::CarInstance> cars;
    eacp::Vector<blendiny::Traffic::PlayerCar> obstacles;
};

// Whether it is where one of the moved cars belongs.
bool isInParkingPlace(const blendiny::Movement::Body& body,
                      const blendiny::Movement::CollisionWorld& world);

// Puts those that stand still back in their parking places, once nobody can see
// either place and no other car is in the way.
void putBackUnseen(blendiny::Movement::CollisionWorld& world,
                   std::span<const blendiny::Movement::Body> movingCars,
                   const Sight& sight);
