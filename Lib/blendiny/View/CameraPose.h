#pragma once

#include <eacp/Core/Maths/Maths.h>

#include <limits>

namespace blendiny::View
{
using eacp::Maths::Mat4;
using eacp::Maths::Vec2;
using eacp::Maths::Vec3;

// What a renderer needs from any camera. Angles are in radians: yaw 0 looks uptown
// (-z) and grows clockwise seen from above, positive pitch looks up, and positive
// roll raises the camera's right side.
struct CameraPose
{
    Vec3 getForward() const;
    Vec3 getRight() const;
    Vec3 getUp() const;

    Mat4 getView() const;

    // Reversed depth: near is 1 and far is 0, so clear depth to 0 and compare
    // with GreaterEqual. The aspect ratio is width over height.
    Mat4 getProjection(float aspectRatio) const;
    Mat4 getViewProjection(float aspectRatio) const;

    Vec3 position;
    float yaw = 0.f;
    float pitch = 0.f;
    float roll = 0.f;

    float verticalFov = eacp::Maths::radians(65.f);
    float nearPlane = 0.09f;
    float farPlane = std::numeric_limits<float>::infinity();
};
} // namespace blendiny::View
