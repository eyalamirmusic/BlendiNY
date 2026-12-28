#include "CameraPose.h"

#include <cmath>

namespace blendiny::View
{
namespace Maths = eacp::Maths;

namespace
{
Vec3 levelRight(float yaw)
{
    return {std::cos(yaw), 0.f, std::sin(yaw)};
}
} // namespace

Vec3 CameraPose::getForward() const
{
    auto level = std::cos(pitch);
    return {std::sin(yaw) * level, std::sin(pitch), -std::cos(yaw) * level};
}

Vec3 CameraPose::getRight() const
{
    auto right = levelRight(yaw);
    auto up = Maths::cross(right, getForward());
    return right * std::cos(roll) + up * std::sin(roll);
}

Vec3 CameraPose::getUp() const
{
    return Maths::cross(getRight(), getForward());
}

Mat4 CameraPose::getView() const
{
    // Rotating about the origin keeps the direction exact far from it.
    return Mat4::lookAt({}, getForward(), getUp())
           * Mat4::translation(position * -1.f);
}

Mat4 CameraPose::getProjection(float aspectRatio) const
{
    return Mat4::perspectiveReversedZ(aspectRatio, verticalFov, nearPlane, farPlane);
}

Mat4 CameraPose::getViewProjection(float aspectRatio) const
{
    return getProjection(aspectRatio) * getView();
}
} // namespace blendiny::View
