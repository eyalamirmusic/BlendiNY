#pragma once

#include "Car.h"
#include "PlanVector.h"

#include <limits>
#include <optional>
#include <span>

namespace blendiny::Movement
{
// A box on the ground plane that a car can run into. Metres, seconds, radians and
// kilograms.
struct Body
{
    static constexpr auto unmovable = std::numeric_limits<double>::infinity();

    // Its weight is spread evenly over the box.
    static Body
        box(const CarPose& pose, double halfLength, double halfWidth, double mass);

    PlanVector velocityAt(PlanVector point) const;

    // Changes the velocity and the spin. The impulse is in kg m/s.
    void push(PlanVector impulse, PlanVector point);

    // Tells a repeated hit from one on another body, so keep it between frames.
    int id = 0;

    CarPose pose;
    double halfLength = 0.0;
    double halfWidth = 0.0;

    // A circle instead of a box, with the half width as its radius.
    bool isRound = false;

    PlanVector velocity {};

    // Positive clockwise, like yaw.
    double spin = 0.0;

    double mass = unmovable;
    double yawInertia = unmovable;

    // Takes a push only along its own heading and never turns or makes way.
    bool keepsLane = false;

    // Its brakes are on, so it slides to a stop sooner than one that was moving.
    bool isParked = false;
};

struct BodyContact
{
    // Unit length, from the other body towards the first one.
    PlanVector normal;

    // The middle of the edge they share, or the corner that touches.
    PlanVector point;

    // How far along the normal they overlap.
    double depth = 0.0;
};

std::optional<BodyContact> contactBetween(const Body& body, const Body& other);

struct FirstTouch
{
    std::size_t index = 0;
    BodyContact contact;

    // How much of the move leaves the body clear of all the others.
    double clearShare = 0.0;
};

// What `body` meets first on its way to `target`, whose yaw must not be wrapped.
// Leaves out a body it already overlaps when the move brings them apart.
std::optional<FirstTouch> firstTouch(const Body& body,
                                     const CarPose& target,
                                     std::span<const Body> others);

CarPose poseBetween(const CarPose& from, const CarPose& to, double share);

// How fast the two approach each other at the contact, or 0 when they part.
double closingSpeed(const Body& body, const Body& other, const BodyContact& contact);

// What the contact gives `body`, in kg m/s. The other one gets the opposite.
PlanVector contactImpulse(const Body& body,
                          const Body& other,
                          const BodyContact& contact,
                          double bounce);
} // namespace blendiny::Movement
