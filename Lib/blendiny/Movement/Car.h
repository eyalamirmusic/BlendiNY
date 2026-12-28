#pragma once

#include <blendiny/World/Points.h>

#include <optional>
#include <span>

namespace blendiny::Movement
{
struct DriverInput
{
    // Pedals go from 0 to 1. The brake also reverses, once the car has stopped.
    double throttle = 0.0;
    double brake = 0.0;

    // 1 is full left, -1 full right.
    double steering = 0.0;

    bool handbrake = false;
};

struct RoadConditions
{
    // 1 when dry.
    double grip() const;

    // Both from 0 to 1.
    double wetness = 0.0;
    double rain = 0.0;

    bool stonePaving = false;

    // The yaw of the lane being followed, which the car eases towards when it
    // is nearly aligned and not being steered.
    std::optional<double> laneYaw;
};

class CollisionWorld;
struct Body;

struct CarPose
{
    double x = 0.0;
    double z = 0.0;
    double yaw = 0.0;
};

struct WallHit
{
    // How fast the car met the wall, along the wall's normal.
    double closingSpeed = 0.0;

    double secondsAgo = 0.0;

    // Set when it was another body rather than a wall.
    std::optional<int> bodyId {};
};

// Metres, seconds and radians. Yaw 0 faces uptown (-z) and grows clockwise seen
// from above.
struct Car
{
    static constexpr auto wheelbase = 2.92;
    static constexpr auto maxSpeed = 24.0;
    static constexpr auto maxReverseSpeed = 6.7;

    // Drives as if on endless open road.
    void advance(const DriverInput& input,
                 const RoadConditions& road,
                 double seconds);

    // Stops at walls, grass and water, or slides along them. A car that starts on
    // ground it cannot drive on stays there until one step would free it.
    void advance(const DriverInput& input,
                 const RoadConditions& road,
                 const CollisionWorld& world,
                 double seconds);

    // Also collides with bodies near the car, at its level. They stay where they
    // are, except that a hit changes their velocity and spin, and that one already
    // overlapping the car may be pushed out. Move them between calls.
    void advance(const DriverInput& input,
                 const RoadConditions& road,
                 const CollisionWorld& world,
                 std::span<Body> bodies,
                 double seconds);

    World::PointXZ position() const { return {(float) x, (float) z}; }
    CarPose pose() const { return {x, z, yaw}; }

    // The middle of the car, in doubles because a slow car moves less in one step
    // than a float can resolve at the city's far end.
    double x = 0.0;
    double z = 0.0;

    double yaw = 0.0;

    // Negative in reverse.
    double speed = 0.0;

    // Positive to the left.
    double wheelAngle = 0.0;

    double secondsUntilReverse = 0.0;

    // What a collision leaves until the tyres grip again: sideways speed, positive
    // to the right, and radians per second, positive clockwise.
    double slide = 0.0;
    double spin = 0.0;

    // How long a hard frontal hit still keeps the pedals from working.
    double secondsWithoutPedals = 0.0;

    std::optional<WallHit> lastHit {};
};
} // namespace blendiny::Movement
