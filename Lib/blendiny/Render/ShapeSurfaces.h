#pragma once

#include "Mesh.h"

#include <array>
#include <span>

namespace blendiny::Render
{
// One ring of a turned surface, in metres from its axis and along it.
struct ProfileRing
{
    float radius = 0.f;
    float height = 0.f;
};

// Boxes, rods and turned surfaces for a builder that knows how its vertices look.
// Triangles are counter-clockwise seen from outside.
class ShapeSurfaces
{
public:
    virtual ~ShapeSurfaces() = default;

protected:
    // Returns the vertex's index.
    virtual std::uint32_t addVertex(const Vec3& position, const Vec3& normal) = 0;
    virtual void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) = 0;

    void addBox(const Vec3& centre, const Vec3& size);

    // With open ends.
    void addRod(const Vec3& from, const Vec3& to, float radius, int sides);

    // The profile runs up the outside and down the inside. A ring with radius 0
    // closes an end.
    void addTurned(std::span<const ProfileRing> rings,
                   int sides,
                   const Vec3& foot = {},
                   const Vec3& axis = {0.f, 1.f, 0.f});

    // Between pairs of vertices, whose second is further along the axis.
    void stitch(std::uint32_t first, int numQuads);

private:
    // Counter-clockwise seen from where `normal` points.
    void addQuad(const std::array<Vec3, 4>& corners, const Vec3& normal);

    void addSide(const Vec3& centre,
                 const Vec3& outwards,
                 const Vec3& right,
                 const Vec3& up);
};
} // namespace blendiny::Render
