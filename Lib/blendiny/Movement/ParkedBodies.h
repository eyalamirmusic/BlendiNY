#pragma once

#include "Body.h"
#include "PlanAxes.h"
#include "PlanGrid.h"

#include <memory>

namespace blendiny::Movement
{
// Boxes that stand still until they are moved, such as parked cars, found by where
// they are. They block at every height. Safe to query from several threads at once.
// A copy costs little, and moving bodies in it leaves the others alone.
class ParkedBodies
{
public:
    struct MovedBody
    {
        Body body;

        // Where it stood before anything moved it.
        Body parkingPlace;
    };

    ParkedBodies() = default;

    // Their ids must differ.
    explicit ParkedBodies(eacp::Span<const Body> bodies);

    int size() const { return boxes ? boxes->size() : 0; }

    // For someone on foot, who meets boxes with this rounding, so that one which
    // sticks out of a row does not stop them. At a corner it brings them closer by
    // up to 0.414 of it.
    static constexpr auto cornerRadius = 0.22;

    // Whether the point is inside a rounded box or closer to one than `clearance`.
    bool isWithin(PlanVector point, double clearance) const;

    // Moves the point `clearance` away from each rounded box it is closer to.
    // Between two boxes the result can be too close to one of them.
    PlanVector pushOut(PlanVector point, double clearance) const;

    bool overlap(const Body& body) const;

    // Copies of those that reach into the circle. Nothing can push them until
    // letThemMove() is called.
    eacp::Vector<Body> near(PlanVector centre, double radius) const;

    // For an owner that calls move() with those that a hit has pushed.
    void letThemMove() { areMovable = true; }

    // Puts the body with that id where this one is, at most `longestMove` metres
    // from where it was.
    static constexpr auto longestMove = 30.0;
    void move(const Body& body);

    void putBack(int id);

    const eacp::Vector<MovedBody>& getMoved() const { return moved; }

    // Where the body with that id is, or nothing when that is not near the point.
    std::optional<Body> find(int id, PlanVector nearPoint) const;

    // Grows whenever a body is moved or put back.
    int changeCount() const { return numChanges; }

private:
    struct Box
    {
        explicit Box(const Body& bodyToUse);

        // Zero or less inside.
        double distanceTo(PlanVector point, double radiusOfCorners) const;
        PlanVector pushOut(PlanVector point, double clearance) const;

        PlanVector centre() const { return {body.pose.x, body.pose.z}; }
        double reach() const { return distanceToCorner; }

        Body body;
        PlanAxes axes;
        double distanceToCorner = 0.0;
    };

    // Of the moved ones, or their number when it has not moved.
    int movedIndexOf(int id) const;

    template <typename Visitor>
    void forEachWithin(PlanVector centre, double radius, Visitor&& visit) const;

    // Where all of them stood at first.
    std::shared_ptr<const PlanGrid<Box>> boxes;

    // Side by side.
    eacp::Vector<MovedBody> moved;
    eacp::Vector<Box> movedBoxes;

    bool areMovable = false;
    int numChanges = 0;
};
} // namespace blendiny::Movement
