#pragma once

#include "CameraPose.h"

#include <blendiny/Movement/Car.h>
#include <blendiny/Movement/CollisionWorld.h>

namespace blendiny::View
{
enum class CarView
{
    Chase,
    Driver,
    Hood
};

// One frame of input, free of any window or device.
struct CarCameraInput
{
    // Where the car is at the end of the frame.
    Movement::CarPose car;

    // Metres per second, negative in reverse.
    double speed = 0.0;

    // Pointer movement since the last frame, x right and y down.
    Vec2 look {};

    // While held, shows the car from the front, whatever the view.
    bool lookBack = false;

    double seconds = 0.0;
};

// How a car rests on the road: the height of the ground below its middle, in metres,
// and its tilt in radians. Positive pitch raises the front, and positive roll the
// right side.
struct CarStance
{
    static CarStance of(const Movement::CollisionWorld& world,
                        const Movement::CarPose& car);

    double height = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
};

// Follows a car from behind, from the driver's seat or from its hood. The chase
// view comes closer when a building is in the way, but never closer than
// `shortestDistance`, even if that is inside the building.
class CarCamera
{
public:
    static constexpr auto shortestDistance = 2.76;
    static constexpr auto wheelPixelsPerNotch = 100.0;

    // For each degree of the vertical field of view.
    static constexpr auto radiansPerLookCount = 0.000039;

    CarCamera(const Movement::CollisionWorld& world, const Movement::CarPose& car);

    // Also snaps when the car has moved further than it can drive in the frame.
    void update(const Movement::CollisionWorld& world, const CarCameraInput& input);

    // Goes straight to the car and looks ahead without zoom, keeping the view.
    void snapTo(const Movement::CollisionWorld& world,
                const Movement::CarPose& car,
                double speed = 0.0);

    // Positive to see more, until the view changes. A notch of a mouse wheel is
    // `wheelPixelsPerNotch`. Takes effect at the next update().
    void zoom(double wheelPixels);

    // The picture's width over its height. Narrow pictures see more.
    void setAspectRatio(double newRatio);

    // Takes effect at the next update().
    void setView(CarView newView);
    void showNextView();
    CarView getView() const { return view; }

    const CameraPose& getPose() const { return pose; }

    // Smoothed. Draw the car with it, or it shakes in the views from inside.
    CarStance getStance() const
    {
        return {carHeight.value, carPitch.value, carRoll.value};
    }

private:
    // Trails a target that is taken to move evenly during each frame, so the
    // result does not depend on the frame rate.
    struct Follower
    {
        void snapTo(double newTarget);
        void follow(double newTarget, double rate, double seconds);

        double value = 0.0;
        double target = 0.0;
    };

    bool isTeleport(const CarCameraInput& input) const;
    void turnHead(const CarCameraInput& input);
    void recentre();

    void moveTo(const Movement::CollisionWorld& world,
                const CarCameraInput& input,
                bool snap);
    void chase(const Movement::CollisionWorld& world,
               const CarCameraInput& input,
               bool snap);
    void rideIn(const CarCameraInput& input);
    void setFieldOfView(double degreesInWidePicture);

    CarView view = CarView::Chase;
    bool viewChanged = false;
    bool wasLookingBack = false;
    Movement::CarPose lastCar;

    double lookYaw = 0.0;
    double lookPitch = 0.0;
    double secondsUntilRecentring = 0.0;

    double zoomDegrees = 0.0;
    double widePictureDegrees = 0.0;
    double aspectRatio = 16.0 / 9.0;

    Follower trailingYaw;
    Follower distance;
    Follower lift;
    Follower slopeBehind;
    Follower carHeight;
    Follower carPitch;
    Follower carRoll;

    CameraPose pose;
};
} // namespace blendiny::View
