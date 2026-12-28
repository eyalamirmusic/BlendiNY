#include "SidewalkRoom.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace blendiny::Pedestrians
{
namespace
{
// Of the middle of the body.
constexpr auto kerbClearance = 0.2;
constexpr auto wallClearance = Movement::CollisionWorld::wallClearance;
constexpr auto postClearance = 0.246;

// Kept when looking for room, so that a walker who has found it also fits in it a
// little further on.
constexpr auto spareRoom = 0.03;
constexpr auto roomStep = 0.1;
constexpr auto fitStep = 0.01;

std::optional<int> surfaceAt(const Movement::CollisionWorld& world,
                             World::PointXZ point)
{
    auto ground = world.getGround().levelAt(point);
    return ground ? std::optional {ground->surface} : std::nullopt;
}
} // namespace

World::PointXZ besideWalker(const WalkerPose& pose, double side)
{
    return {(float) (pose.position.x + std::cos(pose.heading) * side),
            (float) (pose.position.z - std::sin(pose.heading) * side)};
}

SidewalkRoom::SidewalkRoom(const Movement::CollisionWorld& worldToUse)
    : world(&worldToUse)
{
}

void SidewalkRoom::setCar(const CarInTheWay* newCar)
{
    car.reset();

    if (newCar != nullptr)
        car.emplace(*newCar);
}

bool SidewalkRoom::fits(const WalkerPose& pose, double side) const
{
    return side == 0.0 || isClear(pose, side, 0.0);
}

double SidewalkRoom::fitted(const WalkerPose& pose, double side) const
{
    auto direction = side < 0.0 ? -1.0 : 1.0;

    for (auto metres = std::abs(side); metres > 0.0; metres -= fitStep)
        if (fits(pose, direction * metres))
            return direction * metres;

    return 0.0;
}

double SidewalkRoom::metresBeside(const WalkerPose& pose,
                                  double direction,
                                  double wanted) const
{
    auto room = 0.0;

    while (room < wanted)
    {
        auto next = std::min(room + roomStep, wanted);

        if (!isClear(pose, direction * next, spareRoom))
            break;

        room = next;
    }

    return room;
}

bool SidewalkRoom::isClear(const WalkerPose& pose, double side, double spare) const
{
    auto point = besideWalker(pose, side);
    auto towardsKerb = std::copysign(kerbClearance + spare, side);
    auto surface = surfaceAt(*world, pose.position);

    return surface && surfaceAt(*world, point) == surface
           && surfaceAt(*world, besideWalker(pose, side + towardsKerb)) == surface
           && isClearOfObstacles(point, spare);
}

bool SidewalkRoom::fits(World::PointXZ from, World::PointXZ place) const
{
    auto x = (double) place.x - from.x;
    auto z = (double) place.z - from.z;
    auto metres = std::hypot(x, z);

    if (metres == 0.0)
        return true;

    auto share = kerbClearance / metres;
    auto towardsKerb = World::PointXZ {(float) (place.x + x * share),
                                       (float) (place.z + z * share)};

    return isOnSameGround(from, place) && isOnSameGround(from, towardsKerb)
           && isClearOfWallsAndPosts(place, 0.0)
           && (!car || !car->isOnSidewalk() || !car->isInTheWayAt(place));
}

bool SidewalkRoom::isOnSameGround(World::PointXZ a, World::PointXZ b) const
{
    auto surface = surfaceAt(*world, a);
    return surface && surfaceAt(*world, b) == surface;
}

bool SidewalkRoom::isClearOfObstacles(World::PointXZ place, double spare) const
{
    return (!car || !car->isInTheWayAt(place))
           && isClearOfWallsAndPosts(place, spare);
}

bool SidewalkRoom::isClearOfWallsAndPosts(World::PointXZ place, double spare) const
{
    auto middle = Movement::PlanVector {place.x, place.z};
    return !world->getPosts().isWithin(middle, postClearance + spare)
           && !world->isNearBuilding(middle, wallClearance + spare);
}
} // namespace blendiny::Pedestrians
