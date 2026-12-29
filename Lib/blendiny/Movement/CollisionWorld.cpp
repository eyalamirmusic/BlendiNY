#include "CollisionWorld.h"

#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/World/Surface.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace blendiny::Movement
{
using World::PointXZ;

namespace
{
constexpr auto tooCloseToTellTheSide = 0.001;
constexpr auto settledWithin = 1e-6;

// One pass leaves a walker in an inner corner bouncing between its two walls.
constexpr auto maxPushOutPasses = 8;
constexpr auto roomToBePushedAround = 1.0;

PlanVector operator+(PlanVector a, PlanVector b)
{
    return {a.x + b.x, a.z + b.z};
}

PlanVector operator-(PlanVector a, PlanVector b)
{
    return {a.x - b.x, a.z - b.z};
}

PlanVector operator*(PlanVector vector, double scale)
{
    return {vector.x * scale, vector.z * scale};
}

double dot(PlanVector a, PlanVector b)
{
    return a.x * b.x + a.z * b.z;
}

double squaredLength(PlanVector vector)
{
    return dot(vector, vector);
}

PlanVector exact(PointXZ point)
{
    return {point.x, point.z};
}

PlanVector closestOnSegment(PlanVector from, PlanVector to, PlanVector point)
{
    auto along = to - from;
    auto length = squaredLength(along);

    if (length == 0.0)
        return from;

    return from + along * std::clamp(dot(point - from, along) / length, 0.0, 1.0);
}

struct ClosestWall
{
    void consider(const World::Ring& ring, PlanVector from)
    {
        if (ring.empty())
            return;

        auto previous = exact(ring.back());

        for (auto ringPoint: ring)
        {
            auto corner = exact(ringPoint);
            auto candidate = closestOnSegment(previous, corner, from);
            auto candidateDistance = squaredLength(from - candidate);

            if (candidateDistance < squaredDistance)
            {
                point = candidate;
                squaredDistance = candidateDistance;
            }

            previous = corner;
        }
    }

    PlanVector point;
    double squaredDistance = std::numeric_limits<double>::infinity();
};

ClosestWall closestWallOf(const Footprint& building, PlanVector point)
{
    auto wall = ClosestWall {};
    wall.consider(building.outline, point);

    for (auto& hole: building.holes)
        wall.consider(hole, point);

    return wall;
}

PlanVector pushedOutOf(const Footprint& building, PlanVector point)
{
    auto wall = closestWallOf(building, point);
    auto distance = std::sqrt(wall.squaredDistance);

    if (distance > CollisionWorld::wallClearance - settledWithin
        || distance < tooCloseToTellTheSide)
        return point;

    auto side = building.contains(point.rounded()) ? -1.0 : 1.0;
    auto scale = side * CollisionWorld::wallClearance / distance;

    return wall.point + (point - wall.point) * scale;
}

struct Turn
{
    PlanVector project(PlanVector move) const
    {
        auto turned = PlanVector {cosine * move.x - sine * move.z,
                                  sine * move.x + cosine * move.z};
        return turned * cosine;
    }

    double cosine = 1.0;
    double sine = 0.0;
};

constexpr auto halfRootOfThree = 0.8660254037844386;

constexpr auto slidingTurns = std::array {Turn {halfRootOfThree, 0.5},
                                          Turn {halfRootOfThree, -0.5},
                                          Turn {0.5, halfRootOfThree},
                                          Turn {0.5, -halfRootOfThree}};

bool isBetweenStreets(const eacp::Vector<World::SohoStreet>& streets, float position)
{
    for (auto index = 1; index < streets.size(); ++index)
    {
        auto& before = streets[index - 1];
        auto& after = streets[index];

        if (position > before.centre + before.halfWidth
            && position < after.centre - after.halfWidth)
            return true;
    }

    return false;
}

bool isWithinStreets(const eacp::Vector<World::SohoStreet>& streets, double position)
{
    constexpr auto tolerance = 0.003;

    if (streets.empty())
        return false;

    auto& first = streets.front();
    auto& last = streets.back();

    return position >= first.centre - first.halfWidth - tolerance
           && position <= last.centre + last.halfWidth + tolerance;
}
} // namespace

CollisionWorld::CollisionWorld(GroundLevels groundToUse,
                               Footprints footprintsToUse,
                               World::Terrain terrainToUse)
    : ground(std::make_shared<const GroundLevels>(std::move(groundToUse)))
    , footprints(std::make_shared<const Footprints>(std::move(footprintsToUse)))
    , terrain(std::make_shared<const World::Terrain>(std::move(terrainToUse)))
{
}

CollisionWorld CollisionWorld::ofCity(const eacp::Vector<World::Tile>& archivedTiles,
                                      const World::CityPlan& plan)
{
    auto soho = World::Soho::embedded();
    return ofCity(archivedTiles, soho, Shapes::sohoBuildings(soho, plan));
}

CollisionWorld
    CollisionWorld::ofCity(const eacp::Vector<World::Tile>& archivedTiles,
                           const World::Soho& soho,
                           const eacp::Vector<World::Building>& sohoBuildings)
{
    auto world =
        CollisionWorld {GroundLevels {archivedTiles, Shapes::sohoGround(soho)},
                        Footprints {archivedTiles, sohoBuildings},
                        World::Terrain::embedded()};

    world.sohoNorthSouthStreets = soho.northSouthStreets;
    world.sohoEastWestStreets = soho.eastWestStreets;
    return world;
}

void CollisionWorld::setParkedBodies(ParkedBodies newBodies)
{
    parkedBodies = std::move(newBodies);
}

void CollisionWorld::setPosts(Posts newPosts)
{
    posts = std::move(newPosts);
}

bool CollisionWorld::isBuildingLot(PointXZ point) const
{
    auto found = ground->levelAt(point);

    return (found && found->surface == (int) World::Surface::Land)
           || (isBetweenStreets(sohoNorthSouthStreets, point.x)
               && isBetweenStreets(sohoEastWestStreets, point.z));
}

bool CollisionWorld::isInSoho(PlanVector point) const
{
    return isWithinStreets(sohoNorthSouthStreets, point.x)
           && isWithinStreets(sohoEastWestStreets, point.z);
}

float CollisionWorld::floorHeight(PointXZ point) const
{
    auto found = ground->levelAt(point);
    return terrain->heightAt(point) + (found ? found->level : 0.f);
}

bool CollisionWorld::canStand(PointXZ point, float feet) const
{
    if (feet > terrain->heightAt(point) + highestDrop)
        return false;

    auto found = ground->levelAt(point);

    return found && found->surface != (int) World::Surface::Water
           && !footprints->contains(point);
}

bool CollisionWorld::isRoad(PointXZ point) const
{
    auto found = ground->levelAt(point);
    return found && found->surface == (int) World::Surface::Asphalt
           && !footprints->blocksRoadAt(point);
}

bool CollisionWorld::canDrive(PointXZ point) const
{
    auto found = ground->levelAt(point);

    if (!found)
        return false;

    switch ((World::Surface) found->surface)
    {
        case World::Surface::Asphalt:
            return !footprints->blocksRoadAt(point);
        case World::Surface::Flags:
        case World::Surface::Land:
        case World::Surface::Stone:
        case World::Surface::Turf:
        case World::Surface::Curb:
            return !footprints->contains(point);
        default:
            return false;
    }
}

bool CollisionWorld::isInsideBuilding(PointXZ point) const
{
    return footprints->contains(point) && !canDrive(point);
}

bool CollisionWorld::isNearBuilding(PlanVector point, double distance) const
{
    auto isTooClose = [&](const Footprint* building)
    {
        return building->contains(point.rounded())
               || closestWallOf(*building, point).squaredDistance
                      < distance * distance;
    };

    return std::ranges::any_of(
        footprints->buildingsNear(point.rounded(), (float) distance), isTooClose);
}

PlanVector CollisionWorld::pushOut(PlanVector point) const
{
    constexpr auto clearance = (float) wallClearance;

    auto nearby = footprints->buildingsNear(
        point.rounded(), (float) (wallClearance + roomToBePushedAround));

    for (auto pass = 0; pass < maxPushOutPasses; ++pass)
    {
        auto before = point;
        point = parkedBodies.pushOut(point, parkedBodyClearance);
        point = posts.pushOut(point, postClearance);

        for (auto* building: nearby)
            if (building->bounds.contains(point.rounded(), clearance))
                point = pushedOutOf(*building, point);

        if (squaredLength(point - before) < settledWithin * settledWithin)
            break;
    }

    return point;
}

PlanVector
    CollisionWorld::translate(PlanVector position, PlanVector step, float feet) const
{
    constexpr auto leastClearance = parkedBodyClearance - 0.01;
    constexpr auto leastPostClearance = postClearance - 0.01;

    auto isFree = [&](PlanVector point)
    {
        return canStand(point.rounded(), feet)
               && !parkedBodies.isWithin(point, leastClearance)
               && !posts.isWithin(point, leastPostClearance);
    };

    auto target = pushOut(posts.aimedPast(position, position + step, postClearance));

    if (isFree(target))
        return target;

    auto move = target - position;
    auto alongX = PlanVector {move.x, 0.0};
    auto alongZ = PlanVector {0.0, move.z};
    auto mostlyX = std::abs(move.x) > std::abs(move.z);

    for (auto slide: {mostlyX ? alongX : alongZ, mostlyX ? alongZ : alongX})
        if (squaredLength(slide) > 0.0 && isFree(position + slide))
            return position + slide;

    for (auto& turn: slidingTurns)
        if (auto slid = position + turn.project(move); isFree(slid))
            return slid;

    return position;
}
} // namespace blendiny::Movement
