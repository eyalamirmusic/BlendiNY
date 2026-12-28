#pragma once

#include "Crowd.h"

#include <optional>

namespace blendiny::Movement
{
// One frame of input, free of any window or device.
struct WalkerInput
{
    // -1 to 1 each. A short push walks slower, and a diagonal is not faster.
    double forward = 0.0;
    double right = 0.0;

    // From 0, walking, to 1, running.
    double run = 0.0;

    // Whether jump was down at any time in this frame, so that no tap is missed.
    bool jump = false;

    // Radians: 0 looks uptown (-z) and grows clockwise seen from above.
    double yaw = 0.0;
};

// Someone on foot, in metres and seconds. To move them elsewhere, assign a new one.
class Walker
{
public:
    static constexpr auto eyeAboveFeet = 1.655;
    static constexpr auto walkSpeed = 2.25;
    static constexpr auto runSpeed = 5.9;

    Walker(const CollisionWorld& world, PlanVector start);

    // Bumps into the crowd, if there is one.
    void update(const CollisionWorld& world,
                const WalkerInput& input,
                double seconds,
                Crowd* crowd = nullptr);

    PlanVector getPosition() const { return position; }

    // Where the camera goes, with the jump, the landing dip and the bob.
    double getEyeHeight() const;

    // The smoothed height of the floor below, even during a jump.
    double getFloorHeight() const { return floor; }

    bool isAirborne() const { return jump.has_value(); }
    double getDistanceWalked() const { return distanceWalked; }

private:
    struct Jump
    {
        void steer(PlanVector wantedVelocity, bool hasInput, double duration);
        void fall(double duration);

        PlanVector velocity;
        double feet = 0.0;
        double verticalSpeed = 0.0;
        double seconds = 0.0;
    };

    void move(const CollisionWorld& world,
              PlanVector distance,
              double seconds,
              Crowd* crowd);
    void followFloor(const CollisionWorld& world, double seconds);

    PlanVector position;
    double floor = 0.0;
    double distanceWalked = 0.0;

    std::optional<Jump> jump;
    bool jumpWasHeld = false;

    // 1 on touching down, then falls to 0.
    double landing = 0.0;
};
} // namespace blendiny::Movement
