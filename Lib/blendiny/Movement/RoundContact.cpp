#include "RoundContact.h"
#include "PlanAxes.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Movement
{
std::optional<BodyContact> contactWithRound(const Body& box, const Body& round)
{
    auto axes = PlanAxes {box.pose.yaw};
    auto offset = PlanVector {round.pose.x - box.pose.x, round.pose.z - box.pose.z};
    auto along = axes.alongOf(offset);
    auto across = axes.acrossOf(offset);

    auto contactAt = [&](double pointAlong,
                         double pointAcross,
                         double normalAlong,
                         double normalAcross,
                         double depth)
    {
        auto toWorld = [&](double forwards, double sideways)
        {
            return PlanVector {forwards * axes.forward.x + sideways * axes.right.x,
                               forwards * axes.forward.z + sideways * axes.right.z};
        };

        auto point = toWorld(pointAlong, pointAcross);
        return BodyContact {toWorld(normalAlong, normalAcross),
                            {box.pose.x + point.x, box.pose.z + point.z},
                            depth};
    };

    auto radius = round.halfWidth;
    auto nearestAlong = std::clamp(along, -box.halfLength, box.halfLength);
    auto nearestAcross = std::clamp(across, -box.halfWidth, box.halfWidth);
    auto distance = std::hypot(along - nearestAlong, across - nearestAcross);

    if (distance >= radius)
        return {};

    if (distance > 0.0)
        return contactAt(nearestAlong,
                         nearestAcross,
                         (nearestAlong - along) / distance,
                         (nearestAcross - across) / distance,
                         radius - distance);

    auto toEnd = box.halfLength - std::abs(along);
    auto toSide = box.halfWidth - std::abs(across);

    if (toEnd < toSide)
    {
        auto end = std::copysign(1.0, along);
        return contactAt(end * box.halfLength, across, -end, 0.0, toEnd + radius);
    }

    auto side = std::copysign(1.0, across);
    return contactAt(along, side * box.halfWidth, 0.0, -side, toSide + radius);
}
} // namespace blendiny::Movement
