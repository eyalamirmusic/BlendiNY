#include "FlyingCamera.h"

#include <algorithm>
#include <cmath>

namespace blendiny::View
{
namespace Maths = eacp::Maths;

FlyingCamera::FlyingCamera(const FlyingCameraSettings& settingsToUse)
    : settings(settingsToUse)
{
    setDirection(yaw, pitch);
}

void FlyingCamera::look(const Vec2& counts)
{
    auto radiansPerCount = getRadiansPerLookCount();
    setDirection(yaw + counts.x * radiansPerCount,
                 pitch - counts.y * radiansPerCount);
}

void FlyingCamera::setPosition(const Vec3& newPosition)
{
    position = newPosition;
}

void FlyingCamera::setDirection(float newYaw, float newPitch)
{
    yaw = std::remainder(newYaw, Maths::twoPi);
    pitch = std::clamp(newPitch, -settings.maxPitch, settings.maxPitch);
}

void FlyingCamera::setVerticalFov(float radians)
{
    settings.verticalFov = radians;
}

void FlyingCamera::zoomByWheel(float pixels)
{
    if (pixels == 0.f)
        return;

    setVerticalFov(
        std::clamp(settings.verticalFov + pixels * settings.zoomRadiansPerWheelPixel,
                   settings.narrowestFov,
                   settings.widestFov));
}

float FlyingCamera::getRadiansPerLookCount() const
{
    return Maths::degrees(settings.verticalFov)
           * settings.lookRadiansPerCountAndFovDegree;
}

Vec3 FlyingCamera::getForward() const
{
    return getPose().getForward();
}

Vec3 FlyingCamera::getRight() const
{
    return getPose().getRight();
}

Vec3 FlyingCamera::getUp() const
{
    return getPose().getUp();
}

CameraPose FlyingCamera::getPose() const
{
    return {.position = position,
            .yaw = yaw,
            .pitch = pitch,
            .verticalFov = settings.verticalFov,
            .nearPlane = settings.nearPlane,
            .farPlane = settings.farPlane};
}

Mat4 FlyingCamera::getView() const
{
    return getPose().getView();
}

Mat4 FlyingCamera::getProjection(float aspectRatio) const
{
    return getPose().getProjection(aspectRatio);
}

Mat4 FlyingCamera::getViewProjection(float aspectRatio) const
{
    return getPose().getViewProjection(aspectRatio);
}
} // namespace blendiny::View
