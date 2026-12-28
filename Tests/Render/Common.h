#pragma once

#include <blendiny/Render/Mesh.h>

#include <NanoTest/NanoTest.h>

namespace RenderTests
{
using blendiny::Render::Color;
using blendiny::Render::Mesh;
using blendiny::Render::Vec3;

enum class Facing
{
    Outwards,
    Inwards
};

inline void addBoxFace(Mesh& mesh,
                       const Vec3& centre,
                       float halfSize,
                       const Vec3& normal,
                       const Vec3& right,
                       const Color& colour)
{
    const auto up = cross(normal, right);
    const auto middle = centre + normal * halfSize;

    auto corner = [&](float x, float y)
    {
        return mesh.addVertex(
            middle + (right * x + up * y) * halfSize, normal, colour);
    };

    const auto bottomLeft = corner(-1.f, -1.f);
    const auto bottomRight = corner(1.f, -1.f);
    const auto topRight = corner(1.f, 1.f);
    const auto topLeft = corner(-1.f, 1.f);

    mesh.addTriangle(bottomLeft, bottomRight, topRight);
    mesh.addTriangle(bottomLeft, topRight, topLeft);
}

inline Mesh boxAt(const Vec3& centre,
                  float halfSize,
                  const Color& colour,
                  Facing facing = Facing::Outwards)
{
    const Vec3 axes[] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
    auto mesh = Mesh {};

    for (auto axis = 0; axis < 3; ++axis)
        for (auto side: {-1.f, 1.f})
            addBoxFace(mesh,
                       centre,
                       halfSize,
                       axes[axis] * side,
                       axes[(axis + 1) % 3],
                       colour);

    if (facing == Facing::Inwards)
        for (auto first = 0; first < mesh.indices.size(); first += 3)
            std::swap(mesh.indices[first], mesh.indices[first + 1]);

    return mesh;
}
} // namespace RenderTests
