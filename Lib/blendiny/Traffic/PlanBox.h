#pragma once

#include <blendiny/World/Points.h>

#include <cmath>

// Cars and crossings seen from above, in metres.
namespace blendiny::Traffic::Plan
{
struct Vector
{
    Vector(double xToUse, double zToUse)
        : x(xToUse)
        , z(zToUse)
    {
    }

    Vector(World::PointXZ point)
        : x(point.x)
        , z(point.z)
    {
    }

    Vector operator-(Vector other) const { return {x - other.x, z - other.z}; }
    Vector operator+(Vector other) const { return {x + other.x, z + other.z}; }
    Vector operator*(double scale) const { return {x * scale, z * scale}; }

    double dot(Vector other) const { return x * other.x + z * other.z; }
    double cross(Vector other) const { return x * other.z - z * other.x; }
    double length() const { return std::hypot(x, z); }

    double x;
    double z;
};

struct Box
{
    double radius() const { return std::hypot(halfLength, halfWidth); }

    // How far the box reaches from its middle along a direction of length 1.
    double reachAlong(Vector direction) const
    {
        return halfLength * std::abs(forward.dot(direction))
               + halfWidth * std::abs(forward.cross(direction));
    }

    Vector centre;
    Vector forward;
    double halfLength;
    double halfWidth;
};

inline bool
    areApartAlongSidesOf(const Box& box, const Box& other, double clearance = 0.0)
{
    auto offset = other.centre - box.centre;
    auto side = Vector {-box.forward.z, box.forward.x};

    return std::abs(offset.dot(box.forward))
               >= box.halfLength + other.reachAlong(box.forward) + clearance
           || std::abs(offset.dot(side))
                  >= box.halfWidth + other.reachAlong(side) + clearance;
}

inline bool doTouch(const Box& a, const Box& b, double clearance = 0.0)
{
    return !areApartAlongSidesOf(a, b, clearance)
           && !areApartAlongSidesOf(b, a, clearance);
}
} // namespace blendiny::Traffic::Plan
