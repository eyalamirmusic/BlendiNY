#pragma once

#include "CarInTheWay.h"

namespace blendiny::Pedestrians
{
// Metres to the left of the way the walker faces, negative to the right.
World::PointXZ besideWalker(const WalkerPose& pose, double side);

// How far walkers can step off their route's line without leaving the sidewalk or
// coming too close to a wall or a post. Leaves out parked cars, which stand on the
// road.
class SidewalkRoom
{
public:
    // Keeps a reference to the world.
    explicit SidewalkRoom(const Movement::CollisionWorld& worldToUse);

    // Leaves no room at the car until the next call. It may be null, and is copied.
    void setCar(const CarInTheWay* newCar);

    // The line itself, where `side` is 0, always fits.
    bool fits(const WalkerPose& pose, double side) const;

    // The part of `side` that fits, towards the line.
    double fitted(const WalkerPose& pose, double side) const;

    // From the line, to the left where `direction` is 1 and to the right where it is
    // -1. At most `wanted`.
    double
        metresBeside(const WalkerPose& pose, double direction, double wanted) const;

    // Whether someone who belongs at `from` can stand at `place` instead. Leaves out a
    // car on the road.
    bool fits(World::PointXZ from, World::PointXZ place) const;

    // False where either has no ground.
    bool isOnSameGround(World::PointXZ a, World::PointXZ b) const;

    // Of walls, posts and the car.
    bool isClearOfObstacles(World::PointXZ place, double spare = 0.0) const;

private:
    bool isClear(const WalkerPose& pose, double side, double spare) const;
    bool isClearOfWallsAndPosts(World::PointXZ place, double spare) const;

    const Movement::CollisionWorld* world = nullptr;
    std::optional<CarInTheWay> car;
};
} // namespace blendiny::Pedestrians
