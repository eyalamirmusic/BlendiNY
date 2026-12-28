#include "StandingPlace.h"

#include <cmath>
#include <numbers>

namespace blendiny::Movement
{
using World::PointXZ;

namespace
{
constexpr auto fullTurn = 2.0 * std::numbers::pi;

constexpr auto numRings = 72;
constexpr auto numCloseRings = 25;
constexpr auto pointsPerRing = 30;
constexpr auto closeRingSpacing = 0.58;
constexpr auto farRingSpacing = 1.86;
constexpr auto closeRingsRadius = numCloseRings * closeRingSpacing;
constexpr auto ringTwistPerMetre = 0.14;

constexpr auto roomToStart = 0.428;
constexpr auto numRoomProbes = 12;
constexpr auto roomBesideParkedBody = 0.32;
constexpr auto roomBesidePost = 0.25;

constexpr double ringRadius(int ring)
{
    if (ring <= numCloseRings)
        return ring * closeRingSpacing;

    return closeRingsRadius + (ring - numCloseRings) * farRingSpacing;
}

static_assert((float) ringRadius(numRings) == standingPlaceReach);

PointXZ pointAround(PointXZ centre, double yaw, double distance)
{
    auto point = PlanVector {centre.x + std::sin(yaw) * distance,
                             centre.z - std::cos(yaw) * distance};
    return point.rounded();
}

bool hasRoomAround(const CollisionWorld& world, PointXZ point)
{
    for (auto probe = 0; probe < numRoomProbes; ++probe)
    {
        auto yaw = fullTurn * probe / numRoomProbes;
        auto beside = pointAround(point, yaw, roomToStart);

        if (!world.canStand(beside, world.floorHeight(beside)))
            return false;
    }

    return true;
}

std::optional<StandingPlace> standingPlaceAt(const CollisionWorld& world,
                                             PointXZ point)
{
    auto floor = world.floorHeight(point);

    if (!world.canStand(point, floor) || world.isBuildingLot(point)
        || world.getParkedBodies().isWithin({point.x, point.z}, roomBesideParkedBody)
        || world.getPosts().isWithin({point.x, point.z}, roomBesidePost)
        || !hasRoomAround(world, point))
        return {};

    return StandingPlace {point, floor};
}
} // namespace

std::optional<StandingPlace>
    findStandingPlace(const CollisionWorld& world, PointXZ wanted, double yaw)
{
    if (auto place = standingPlaceAt(world, wanted))
        return place;

    for (auto ring = 1; ring <= numRings; ++ring)
    {
        auto radius = ringRadius(ring);
        auto firstYaw = yaw + radius * ringTwistPerMetre;

        for (auto index = 0; index < pointsPerRing; ++index)
        {
            auto towards = firstYaw + fullTurn * index / pointsPerRing;

            if (auto place =
                    standingPlaceAt(world, pointAround(wanted, towards, radius)))
                return place;
        }
    }

    return {};
}
} // namespace blendiny::Movement
