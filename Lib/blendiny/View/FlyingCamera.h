#pragma once

#include "CameraPose.h"

namespace blendiny::View
{
struct FlyingCameraSettings
{
    float verticalFov = eacp::Maths::radians(65.f);
    float nearPlane = 0.09f;
    float farPlane = std::numeric_limits<float>::infinity();

    float lookRadiansPerCountAndFovDegree = 0.000039f;
    float maxPitch = eacp::Maths::radians(89.1f);

    // The limits of zoomByWheel().
    float narrowestFov = eacp::Maths::radians(22.f);
    float widestFov = eacp::Maths::radians(85.f);
    float zoomRadiansPerWheelPixel = eacp::Maths::radians(0.032f);
};

// Angles are in radians: yaw 0 looks uptown (-z) and grows clockwise seen from
// above, and positive pitch looks up.
class FlyingCamera
{
public:
    explicit FlyingCamera(const FlyingCameraSettings& settingsToUse = {});

    // Turns by pointer movement, x right and y down.
    void look(const Vec2& counts);

    void setPosition(const Vec3& newPosition);
    void setDirection(float newYaw, float newPitch);
    void setVerticalFov(float radians);

    // Positive pixels widen the view, as when a browser page scrolls down.
    void zoomByWheel(float pixels);

    const Vec3& getPosition() const { return position; }
    float getYaw() const { return yaw; }
    float getPitch() const { return pitch; }
    float getVerticalFov() const { return settings.verticalFov; }

    // The narrower the view, the finer the look.
    float getRadiansPerLookCount() const;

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
};
} // namespace blendiny::View
