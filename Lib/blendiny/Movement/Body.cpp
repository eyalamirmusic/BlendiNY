#include "Body.h"
#include "PlanAxes.h"
#include "RoundContact.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Movement
{
namespace
{
double dotProduct(PlanVector a, PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

double crossProduct(PlanVector a, PlanVector b)
{
    return a.x * b.z - a.z * b.x;
}

PlanVector difference(PlanVector a, PlanVector b)
{
    return {a.x - b.x, a.z - b.z};
}

PlanVector scaled(PlanVector vector, double factor)
{
    return {vector.x * factor, vector.z * factor};
}

PlanVector sum(PlanVector a, PlanVector b)
{
    return {a.x + b.x, a.z + b.z};
}

PlanVector tangentOf(PlanVector normal)
{
    return {-normal.z, normal.x};
}

PlanVector centreOf(const Body& body)
{
    return {body.pose.x, body.pose.z};
}

// How far the box extends from its centre in a direction.
double extentAlong(const Body& body, PlanVector direction)
{
    auto axes = PlanAxes {body.pose.yaw};

    return body.halfLength * std::abs(axes.alongOf(direction))
           + body.halfWidth * std::abs(axes.acrossOf(direction));
}

struct Interval
{
    double low = 0.0;
    double high = 0.0;
};

// The part of the box that lies furthest in a direction, measured along the
// tangent: a whole side when it is square to the direction, else a corner.
Interval furthestPart(const Body& body, PlanVector direction, PlanVector tangent)
{
    constexpr auto nearlySquare = 0.031;

    auto axes = PlanAxes {body.pose.yaw};
    auto middle = dotProduct(centreOf(body), tangent);
    auto halfWidth = 0.0;

    auto addSide = [&](PlanVector axis, double halfSize)
    {
        auto towards = dotProduct(axis, direction);
        auto reach = halfSize * dotProduct(axis, tangent);

        if (std::abs(towards) > nearlySquare)
            middle += std::copysign(1.0, towards) * reach;
        else
            halfWidth += std::abs(reach);
    };

    addSide(axes.forward, body.halfLength);
    addSide(axes.right, body.halfWidth);

    return {middle - halfWidth, middle + halfWidth};
}

PlanVector contactPoint(const Body& body, const Body& other, PlanVector normal)
{
    auto tangent = tangentOf(normal);
    auto part = furthestPart(body, scaled(normal, -1.0), tangent);
    auto otherPart = furthestPart(other, normal, tangent);

    auto alongTangent =
        (std::max(part.low, otherPart.low) + std::min(part.high, otherPart.high))
        / 2.0;

    auto face = dotProduct(centreOf(body), normal) - extentAlong(body, normal);
    auto otherFace =
        dotProduct(centreOf(other), normal) + extentAlong(other, normal);

    return sum(scaled(normal, (face + otherFace) / 2.0),
               scaled(tangent, alongTangent));
}

Body movedTo(Body body, const CarPose& pose)
{
    body.pose = pose;
    return body;
}

// How much speed in a direction one unit of impulse gives the body at a point.
double yielding(const Body& body, PlanVector point, PlanVector direction)
{
    if (body.keepsLane)
    {
        auto along = PlanAxes {body.pose.yaw}.alongOf(direction);
        return along * along / body.mass;
    }

    auto lever = crossProduct(difference(point, centreOf(body)), direction);
    return 1.0 / body.mass + lever * lever / body.yawInertia;
}

PlanVector relativeVelocity(const Body& body, const Body& other, PlanVector point)
{
    return difference(body.velocityAt(point), other.velocityAt(point));
}
} // namespace

Body Body::box(const CarPose& pose, double halfLength, double halfWidth, double mass)
{
    auto body = Body {};
    body.pose = pose;
    body.halfLength = halfLength;
    body.halfWidth = halfWidth;
    body.mass = mass;
    body.yawInertia = mass * (halfLength * halfLength + halfWidth * halfWidth) / 3.0;

    return body;
}

PlanVector Body::velocityAt(PlanVector point) const
{
    auto offset = difference(point, centreOf(*this));
    return {velocity.x - spin * offset.z, velocity.z + spin * offset.x};
}

void Body::push(PlanVector impulse, PlanVector point)
{
    if (keepsLane)
    {
        auto axes = PlanAxes {pose.yaw};
        auto gained = axes.alongOf(impulse) / mass;
        velocity = sum(velocity, scaled(axes.forward, gained));
        return;
    }

    velocity = sum(velocity, scaled(impulse, 1.0 / mass));
    spin += crossProduct(difference(point, centreOf(*this)), impulse) / yawInertia;
}

std::optional<BodyContact> contactBetween(const Body& body, const Body& other)
{
    if (other.isRound)
        return contactWithRound(body, other);

    if (body.isRound)
    {
        auto contact = contactWithRound(other, body);

        if (contact)
            contact->normal = scaled(contact->normal, -1.0);

        return contact;
    }

    auto axes = PlanAxes {body.pose.yaw};
    auto otherAxes = PlanAxes {other.pose.yaw};
    auto offset = difference(centreOf(body), centreOf(other));

    auto depth = std::numeric_limits<double>::infinity();
    auto normal = PlanVector {};

    for (auto axis:
         std::array {axes.forward, axes.right, otherAxes.forward, otherAxes.right})
    {
        auto distance = dotProduct(offset, axis);
        auto overlap =
            extentAlong(body, axis) + extentAlong(other, axis) - std::abs(distance);

        if (overlap <= 0.0)
            return {};

        if (overlap < depth)
        {
            depth = overlap;
            normal = scaled(axis, std::copysign(1.0, distance));
        }
    }

    return BodyContact {normal, contactPoint(body, other, normal), depth};
}

CarPose poseBetween(const CarPose& from, const CarPose& to, double share)
{
    return {std::lerp(from.x, to.x, share),
            std::lerp(from.z, to.z, share),
            std::lerp(from.yaw, to.yaw, share)};
}

std::optional<FirstTouch>
    firstTouch(const Body& body, const CarPose& target, std::span<const Body> others)
{
    constexpr auto numHalvings = 8;
    constexpr auto leastParting = 1e-5;

    auto result = std::optional<FirstTouch> {};
    auto touchingShare = 1.0;
    auto clearShare = 1.0;

    auto contactAt = [&](const Body& other, double share)
    {
        auto pose = poseBetween(body.pose, target, share);
        return contactBetween(movedTo(body, pose), other);
    };

    for (auto index = std::size_t {0}; index < others.size(); ++index)
    {
        auto& other = others[index];
        auto contact = contactAt(other, touchingShare);

        if (!contact)
            continue;

        if (auto before = contactBetween(body, other))
        {
            if (contact->depth < before->depth - leastParting)
                continue;

            return FirstTouch {index, *contact, 0.0};
        }

        auto clear = 0.0;

        for (auto count = 0; count < numHalvings; ++count)
        {
            auto middle = (clear + touchingShare) / 2.0;

            if (auto earlier = contactAt(other, middle))
            {
                touchingShare = middle;
                contact = earlier;
            }
            else
            {
                clear = middle;
            }
        }

        clearShare = std::min(clearShare, clear);
        result = FirstTouch {index, *contact, clearShare};
    }

    return result;
}

double closingSpeed(const Body& body, const Body& other, const BodyContact& contact)
{
    auto velocity = relativeVelocity(body, other, contact.point);
    return std::max(0.0, -dotProduct(velocity, contact.normal));
}

PlanVector contactImpulse(const Body& body,
                          const Body& other,
                          const BodyContact& contact,
                          double bounce)
{
    constexpr auto friction = 0.26;

    auto& [normal, point, depth] = contact;
    auto tangent = tangentOf(normal);
    auto normalYielding =
        yielding(body, point, normal) + yielding(other, point, normal);
    auto tangentYielding =
        yielding(body, point, tangent) + yielding(other, point, tangent);

    if (normalYielding == 0.0)
        return {};

    auto pushing =
        closingSpeed(body, other, contact) * (1.0 + bounce) / normalYielding;
    auto sliding = dotProduct(relativeVelocity(body, other, point), tangent);
    auto rubbing = std::clamp(
        -sliding / tangentYielding, -friction * pushing, friction * pushing);

    return sum(scaled(normal, pushing), scaled(tangent, rubbing));
}
} // namespace blendiny::Movement
