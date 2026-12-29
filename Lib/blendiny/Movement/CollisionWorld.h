#pragma once

#include "Footprints.h"
#include "GroundLevels.h"
#include "ParkedBodies.h"
#include "PlanVector.h"
#include "Posts.h"

#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Terrain.h>

#include <memory>

namespace blendiny::Movement
{
// Where a walker or a car can be. Safe to query from several threads at once. Copies
// share all that never changes, so that each can have its own moved parked bodies.
class CollisionWorld
{
public:
    // How far a walker is kept from walls.
    static constexpr auto wallClearance = 0.238;

    // The same for the sides of parked bodies.
    static constexpr auto parkedBodyClearance = 0.13;

    static constexpr auto postClearance = 0.19;

    // Split longer moves, or they can pass through a wall.
    static constexpr auto longestStep = 0.104;

    // How far above the terrain a walker may step from.
    static constexpr auto highestDrop = 0.72f;

    CollisionWorld(GroundLevels groundToUse,
                   Footprints footprintsToUse,
                   World::Terrain terrainToUse);

    // Adds SoHo's streets and buildings, which the archive's tiles leave out.
    static CollisionWorld ofCity(const eacp::Vector<World::Tile>& archivedTiles,
                                 const World::CityPlan& plan);

    // The same, for a caller that has built SoHo's buildings already.
    static CollisionWorld ofCity(const eacp::Vector<World::Tile>& archivedTiles,
                                 const World::Soho& soho,
                                 const eacp::Vector<World::Building>& sohoBuildings);

    const GroundLevels& getGround() const { return *ground; }
    const Footprints& getFootprints() const { return *footprints; }
    const World::Terrain& getTerrain() const { return *terrain; }

    // There are none until this is called. Call it before sharing the world.
    void setParkedBodies(ParkedBodies newBodies);
    const ParkedBodies& getParkedBodies() const { return parkedBodies; }

    // To move some of them. No other thread may use this world meanwhile.
    ParkedBodies& getParkedBodies() { return parkedBodies; }

    // The same goes for these.
    void setPosts(Posts newPosts);
    const Posts& getPosts() const { return posts; }

    // The bare terrain's height where there is no ground.
    float floorHeight(World::PointXZ point) const;

    // Leaves out the parked bodies and the posts. `feet` is the height of the floor
    // being walked on, even during a jump.
    bool canStand(World::PointXZ point, float feet) const;

    // Even where the road passes under a building, but not where one blocks it.
    bool isRoad(World::PointXZ point) const;

    // On roads, even those that pass under a building, and on paved ground and
    // lots outside buildings. Leaves out the parked bodies and the posts.
    bool canDrive(World::PointXZ point) const;

    // Whether the ground belongs to a block's buildings: its bare land, or in SoHo
    // everything behind the pavements.
    bool isBuildingLot(World::PointXZ point) const;

    // Up to the outer building fronts of its outermost streets.
    bool isInSoho(PlanVector point) const;

    // False on a road that passes under a building.
    bool isInsideBuilding(World::PointXZ point) const;

    // Whether a building covers the point or has a wall closer to it than `distance`,
    // which is at most a metre.
    bool isNearBuilding(PlanVector point, double distance) const;

    // Where one step from `position` ends: kept clear of walls, parked bodies and
    // posts, sliding along what blocks it, or `position` itself when nothing is
    // free.
    PlanVector translate(PlanVector position, PlanVector step, float feet) const;

private:
    PlanVector pushOut(PlanVector point) const;

    std::shared_ptr<const GroundLevels> ground;
    std::shared_ptr<const Footprints> footprints;
    std::shared_ptr<const World::Terrain> terrain;
    ParkedBodies parkedBodies;
    Posts posts;

    eacp::Vector<World::SohoStreet> sohoNorthSouthStreets;
    eacp::Vector<World::SohoStreet> sohoEastWestStreets;
};
} // namespace blendiny::Movement
