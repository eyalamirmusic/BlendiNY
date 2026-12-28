#include "FlyingCamera.h"

#include <algorithm>
#include <cmath>

namespace blendiny::View
{
namespace Maths = eacp::Maths;

namespace
{
Vec3 limitedToUnitLength(const Vec3& value)
{
    return value * (1.f / std::max(1.f, Maths::length(value)));
}
} // namespace

FlyingCamera::FlyingCamera(const FlyingCameraSettings& settingsToUse)
    : settings(settingsToUse)
{
    setDirection(yaw, pitch);
    setSpeed(speed);
}

void FlyingCamera::update(const FlyingCameraInput& input)
{
    setDirection(yaw + input.look.x * settings.radiansPerLookCount,
                 pitch - input.look.y * settings.radiansPerLookCount);
    setSpeed(speed * std::pow(settings.speedFactorPerStep, input.speedSteps));

    auto move = limitedToUnitLength(input.move);
    auto distance = speed * (input.fast ? settings.fastFactor : 1.f) * input.seconds;

    position = position
               + (getRight() * move.x + getUp() * move.y + getForward() * move.z)
                     * distance;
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

void FlyingCamera::setSpeed(float metresPerSecond)
{
    speed = std::clamp(metresPerSecond, settings.minSpeed, settings.maxSpeed);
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
