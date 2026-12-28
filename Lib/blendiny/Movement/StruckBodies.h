#pragma once

#include "Body.h"

#include <eacp/Core/Utils/Containers.h>

#include <optional>
#include <span>

namespace blendiny::Movement
{
class CollisionWorld;

// Where on its lane a car that was knocked away belongs.
struct LaneTarget
{
    CarPose pose;

    // 0 while the car has to wait for something.
    double wantedSpeed = 0.0;
};

struct StruckBody
{
    Body body;

    // The body steers back to it. One without a lane stays where it ends up.
    std::optional<LaneTarget> lane {};

    double secondsSinceHit = 0.0;

    // How much the last hit changed its speed.
    double hitStrength = 0.0;

    // Until another hit, until its lane is free, or until one with no room needs it
    // to make way.
    bool isResting = false;

    bool isBackInLane = false;

    // How long it has been free to drive back but got nowhere, because of a post, a
    // kerb or a wall in between.
    double secondsStuck = 0.0;
    PlanVector lastProgress {};
};

// Whether a push is strong enough to overcome the tyres. The rest of the time a car
// that nothing has moved yet is like a wall.
bool isKnockedAway(const Body& before, const Body& after);

// Cars that a hit has set free. They slide and spin on their tyres, push each other,
// stop at kerbs, walls and posts, and then steer back to their lanes. The parked cars
// they meet are pushed as well if their world lets them move.
class StruckBodies
{
public:
    static constexpr auto longestStep = 1.0 / 90.0;

    // Takes the body with the velocity and spin that a hit has given it. Replaces
    // the one with the same id.
    void strike(const Body& body);

    // Moves every body. One of `others` that is hit hard becomes a struck body, and
    // one that keeps its lane only changes its velocity. The rest are like walls, as
    // is the player's car, which none of them enters. A parked body that is hit hard
    // becomes a struck body too: move it in the world before the next call.
    void advance(const CollisionWorld& world,
                 std::span<Body> others,
                 const std::optional<Body>& playerCar,
                 double seconds);

    // Null when that body is not a struck one.
    StruckBody* find(int id);

    template <typename Predicate>
    void removeIf(Predicate&& shouldRemove)
    {
        bodies.eraseIf(shouldRemove);
    }

    bool empty() const { return bodies.empty(); }
    auto begin() { return bodies.begin(); }
    auto end() { return bodies.end(); }
    auto begin() const { return bodies.begin(); }
    auto end() const { return bodies.end(); }

private:
    struct Scene;

    void step(Scene& scene, double seconds);
    void holdWedged(const Scene& scene);
    bool separateFromFixed(const Scene& scene, int index);
    bool separateFromStruck(Scene& scene, int index);
    bool separateFromOthers(Scene& scene, int index);
    bool separateFromParked(Scene& scene, int index);
    bool pushAway(Scene& scene, int index, Body& other, const BodyContact& contact);

    eacp::Vector<StruckBody> bodies;
};
} // namespace blendiny::Movement
