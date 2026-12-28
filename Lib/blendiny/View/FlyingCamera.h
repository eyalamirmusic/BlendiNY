#pragma once

#include "CameraPose.h"

namespace blendiny::View
{
struct FlyingCameraSettings
{
    float verticalFov = eacp::Maths::radians(65.f);
    float nearPlane = 0.09f;
    float farPlane = std::numeric_limits<float>::infinity();

    float radiansPerLookCount = 0.0022f;
    float maxPitch = eacp::Maths::radians(89.f);

    // Metres per second.
    float minSpeed = 2.f;
    float maxSpeed = 2000.f;

    float fastFactor = 5.f;
    float speedFactorPerStep = 1.2f;
};

// One frame of input, free of any window or device.
struct FlyingCameraInput
{
    // -1 to 1 along the view's own axes: x right, y up, z forward.
    Vec3 move;

    // Pointer movement since the last frame, x right and y down.
    Vec2 look;

    // Wheel notches since the last frame; positive speeds up.
    float speedSteps = 0.f;

    bool fast = false;
    float seconds = 0.f;
};

// Angles are in radians: yaw 0 looks uptown (-z) and grows clockwise seen from
// above, and positive pitch looks up.
class FlyingCamera
{
public:
    explicit FlyingCamera(const FlyingCameraSettings& settingsToUse = {});

    void update(const FlyingCameraInput& input);

    void setPosition(const Vec3& newPosition);
    void setDirection(float newYaw, float newPitch);
    void setSpeed(float metresPerSecond);

    const Vec3& getPosition() const { return position; }
    float getYaw() const { return yaw; }
    float getPitch() const { return pitch; }
    float getSpeed() const { return speed; }
    float getVerticalFov() const { return settings.verticalFov; }

    Vec3 getForward() const;
    Vec3 getRight() const;
    Vec3 getUp() const;

    CameraPose getPose() const;

    // As in CameraPose.
    Mat4 getView() const;
    Mat4 getProjection(float aspectRatio) const;
    Mat4 getViewProjection(float aspectRatio) const;

private:
    FlyingCameraSettings settings;
    Vec3 position {0.f, 250.f, 600.f};
    float yaw = 0.f;
    float pitch = eacp::Maths::radians(-12.f);
    float speed = 80.f;
};
} // namespace blendiny::View
