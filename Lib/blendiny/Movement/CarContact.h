#pragma once

#include "Body.h"
#include "Car.h"
#include "CollisionWorld.h"

#include <array>

namespace blendiny::Movement
{
// The middle of the car, and eight points near its edge. Only these are tested
// against the world, so a sharp corner can reach in between them.
std::array<PlanVector, 9> sampledPoints(const CarPose& pose);

bool canPlaceCar(const CollisionWorld& world, const CarPose& pose);

// Where on the car something fixed touches it.
struct CarContact
{
    // Unit length, from the thing towards the car.
    PlanVector normal;

    // From -1 at the rear bumper to 1 at the front one.
    double along = 0.0;

    // From -1 on the left side to 1 on the right.
    double across = 0.0;
};

// What stops a move that ends where the car cannot be placed.
CarContact firstContact(const CollisionWorld& world,
                        const CarPose& from,
                        const CarPose& to);

// How far along its normal the contact asks the end of that move to back away.
double distanceToClear(const CarContact& contact,
                       const CarPose& from,
                       const CarPose& to);

// Applies the hit to the car's motion without moving it. `turnRate` is in
// radians per second, clockwise.
void collide(Car& car, const CarContact& contact, double turnRate, double seconds);

// The box other bodies meet, a little larger than the sampled points reach.
Body bodyOf(const Car& car);

// Exchanges momentum between the two without moving either. An unmovable body acts
// like a wall, and one that keeps its lane only changes its speed. The contact's
// normal points towards the car.
void collide(Car& car,
             Body& other,
             const BodyContact& contact,
             double turnRate,
             double seconds);

// Collides the car with the bodies it overlaps and moves them apart. One that is not
// knocked away stays where it is, as long as the car has free ground to move to.
void separate(Car& car,
              std::span<Body> others,
              const CollisionWorld& world,
              double seconds);
} // namespace blendiny::Movement
