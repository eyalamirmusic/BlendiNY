#include "ParkedBodies.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Movement
{
namespace
{
double movedOutwards(double coordinate, double distance)
{
    return coordinate + std::copysign(distance, coordinate);
}
} // namespace

ParkedBodies::Box::Box(const Body& bodyToUse)
    : body(bodyToUse)
    , axes(bodyToUse.pose.yaw)
    , distanceToCorner(std::hypot(bodyToUse.halfLength, bodyToUse.halfWidth))
{
}

double ParkedBodies::Box::distanceTo(PlanVector point, double radiusOfCorners) const
{
    auto offset = PlanVector {point.x - body.pose.x, point.z - body.pose.z};
    auto beyondEnd =
        std::abs(axes.alongOf(offset)) - body.halfLength + radiusOfCorners;
    auto beyondSide =
        std::abs(axes.acrossOf(offset)) - body.halfWidth + radiusOfCorners;

    return std::hypot(std::max(0.0, beyondEnd), std::max(0.0, beyondSide))
           - radiusOfCorners;
}

PlanVector ParkedBodies::Box::pushOut(PlanVector point, double clearance) const
{
    auto offset = PlanVector {point.x - body.pose.x, point.z - body.pose.z};
    auto along = axes.alongOf(offset);
    auto across = axes.acrossOf(offset);
    auto beyondEnd = std::abs(along) - body.halfLength + cornerRadius;
    auto beyondSide = std::abs(across) - body.halfWidth + cornerRadius;
    auto wantedDistance = clearance + cornerRadius;

    if (beyondEnd <= 0.0 && beyondSide <= 0.0)
    {
        if (beyondEnd > beyondSide)
            along = movedOutwards(along, wantedDistance - beyondEnd);
        else
            across = movedOutwards(across, wantedDistance - beyondSide);
    }
    else
    {
        auto fromEnd = std::max(0.0, beyondEnd);
        auto fromSide = std::max(0.0, beyondSide);
        auto distance = std::hypot(fromEnd, fromSide);

        if (distance >= wantedDistance)
            return point;

        auto growth = wantedDistance / distance - 1.0;
        along = movedOutwards(along, fromEnd * growth);
        across = movedOutwards(across, fromSide * growth);
    }

    return {body.pose.x + along * axes.forward.x + across * axes.right.x,
            body.pose.z + along * axes.forward.z + across * axes.right.z};
}

ParkedBodies::ParkedBodies(eacp::Span<const Body> bodies)
{
    auto unsorted = eacp::Vector<Box> {};
    unsorted.reserve((int) bodies.size());

    for (auto& body: bodies)
        unsorted.create(body);

    boxes = std::make_shared<const PlanGrid<Box>>(unsorted);
}

int ParkedBodies::movedIndexOf(int id) const
{
    auto found = std::ranges::find(
        moved, id, [](const MovedBody& car) { return car.body.id; });
    return (int) (found - moved.begin());
}

template <typename Visitor>
void ParkedBodies::forEachWithin(PlanVector centre,
                                 double radius,
                                 Visitor&& visit) const
{
    if (!boxes)
        return;

    if (moved.empty())
    {
        boxes->forEachWithin(centre, radius, visit);
        return;
    }

    boxes->forEachWithin(centre,
                         radius,
                         [&](const Box& box)
                         {
                             if (movedIndexOf(box.body.id) == moved.size())
                                 visit(box);
                         });

    for (auto& box: movedBoxes)
        if (std::hypot(centre.x - box.centre().x, centre.z - box.centre().z)
            <= radius + box.reach())
            visit(box);
}

bool ParkedBodies::isWithin(PlanVector point, double clearance) const
{
    auto found = false;

    forEachWithin(point,
                  clearance,
                  [&](const Box& box)
                  { found |= box.distanceTo(point, cornerRadius) < clearance; });

    return found;
}

PlanVector ParkedBodies::pushOut(PlanVector point, double clearance) const
{
    auto pushed = point;

    forEachWithin(point,
                  2.0 * clearance,
                  [&](const Box& box) { pushed = box.pushOut(pushed, clearance); });

    return pushed;
}

bool ParkedBodies::overlap(const Body& body) const
{
    auto found = false;

    forEachWithin({body.pose.x, body.pose.z},
                  std::hypot(body.halfLength, body.halfWidth),
                  [&](const Box& box)
                  { found = found || contactBetween(body, box.body).has_value(); });

    return found;
}

eacp::Vector<Body> ParkedBodies::near(PlanVector centre, double radius) const
{
    auto found = eacp::Vector<Body> {};

    forEachWithin(centre,
                  radius,
                  [&](const Box& box)
                  {
                      if (box.distanceTo(centre, 0.0) <= radius)
                          found.add(box.body);
                  });

    if (!areMovable)
        for (auto& body: found)
            body.mass = body.yawInertia = Body::unmovable;

    return found;
}

void ParkedBodies::move(const Body& body)
{
    auto index = movedIndexOf(body.id);

    if (index < moved.size())
    {
        moved[index].body = body;
        movedBoxes[index] = Box {body};
        ++numChanges;
        return;
    }

    if (auto before = find(body.id, {body.pose.x, body.pose.z}))
    {
        moved.add({.body = body, .parkingPlace = *before});
        movedBoxes.add(Box {body});
        ++numChanges;
    }
}

void ParkedBodies::putBack(int id)
{
    auto index = movedIndexOf(id);

    if (index == moved.size())
        return;

    moved.removeAt(index);
    movedBoxes.removeAt(index);
    ++numChanges;
}

std::optional<Body> ParkedBodies::find(int id, PlanVector nearPoint) const
{
    auto found = std::optional<Body> {};

    forEachWithin(nearPoint,
                  longestMove,
                  [&](const Box& box)
                  {
                      if (box.body.id == id)
                          found = box.body;
                  });

    return found;
}
} // namespace blendiny::Movement
