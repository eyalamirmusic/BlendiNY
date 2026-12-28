#pragma once

#include "Common.h"

#include <blendiny/Movement/Walker.h>
#include <blendiny/Pedestrians/PersonHash.h>
#include <blendiny/Pedestrians/PushedPeople.h>
#include <blendiny/World/Surface.h>

namespace PedestriansTests
{
using blendiny::Movement::PlanVector;

// The yaw of a walker who goes that way.
inline double yawTowards(PlanVector from, PlanVector to)
{
    return std::atan2(to.x - from.x, from.z - to.z);
}

inline double metresBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

inline PlanVector directionOf(double yaw)
{
    return {std::sin(yaw), -std::cos(yaw)};
}

inline double metresForward(PlanVector from, PlanVector to, double yaw)
{
    auto direction = directionOf(yaw);
    return (to.x - from.x) * direction.x + (to.z - from.z) * direction.z;
}

// A flat sidewalk of 160 m by 160 m with buildings on it. All its places are measured
// from its corner.
struct FlatSidewalk
{
    static constexpr auto east = 4000.0;

    static PlanVector at(double x, double z) { return {east + x, z}; }

    static blendiny::World::Building
        building(float west, float north, float eastEnd, float south)
    {
        constexpr auto start = (float) east;
        auto made = blendiny::World::Building {};
        made.outline = {{start + west, north},
                        {start + eastEnd, north},
                        {start + eastEnd, south},
                        {start + west, south}};
        made.height = 20.f;
        return made;
    }

    static blendiny::Movement::CollisionWorld
        with(const eacp::Vector<blendiny::World::Building>& buildings)
    {
        using namespace blendiny;

        auto ground = World::GroundLayer {};
        ground.surface = (int) World::Surface::Flags;
        ground.points = {{0.f, 0.f}, {160.f, 0.f}, {160.f, 160.f}, {0.f, 160.f}};
        ground.triangleIndices = {0, 2, 1, 0, 3, 2};

        auto tile = World::Tile {};
        tile.key = {25, 0};
        tile.ground = {ground};

        return {Movement::GroundLevels {eacp::Vector<World::Tile> {tile}},
                Movement::Footprints {{}, buildings},
                World::Terrain::embedded()};
    }
};

// A player among people who would stand still, or walk straight on, if nobody pushed
// them.
struct CrowdScene
{
    using Appearance = blendiny::Pedestrians::PedestrianAppearance;

    static constexpr auto frameSeconds = 1.0 / 60.0;

    explicit CrowdScene(blendiny::Movement::CollisionWorld worldToUse)
        : world(std::move(worldToUse))
    {
    }

    void add(PlanVector place, double heading = 0.0, double pace = 0.0)
    {
        auto number = (std::uint32_t) unmoved.size() + 1;
        unmoved.add({.id = blendiny::Pedestrians::personHash(number),
                     .position = place.rounded(),
                     .heading = (float) heading,
                     .pace = (float) pace});
        shown = unmoved;
    }

    void putPlayerAt(PlanVector place)
    {
        player.emplace(world, place);
        update();
    }

    void update()
    {
        for (auto& person: unmoved)
        {
            auto metres = person.pace * (float) frameSeconds;
            person.position.x += std::sin(person.heading) * metres;
            person.position.z += std::cos(person.heading) * metres;
        }

        seconds += frameSeconds;
        shown = unmoved;
        pushed.update(shown, player->getPosition().rounded(), seconds);
    }

    // Returns the metres forward.
    double walk(double yaw, bool isRunning = false)
    {
        auto before = player->getPosition();
        auto input = blendiny::Movement::WalkerInput {
            .forward = 1.0, .run = isRunning ? 1.0 : 0.0, .yaw = yaw};

        player->update(world, input, frameSeconds, &pushed);
        auto metres = metresForward(before, player->getPosition(), yaw);
        update();
        return metres;
    }

    void rest(double secondsOfRest)
    {
        for (auto left = std::lround(secondsOfRest / frameSeconds); left > 0; --left)
            update();
    }

    double pushOf(int person) const
    {
        return distanceBetween(shown[person].position, unmoved[person].position);
    }

    double largestPush() const
    {
        auto largest = 0.0;

        for (auto index = 0; index < shown.size(); ++index)
            largest = std::max(largest, pushOf(index));

        return largest;
    }

    double nearestToPlayer() const
    {
        auto nearest = 1000.0;

        for (auto& person: shown)
            nearest = std::min(
                nearest,
                distanceBetween(person.position, player->getPosition().rounded()));

        return nearest;
    }

    blendiny::Movement::CollisionWorld world;
    blendiny::Pedestrians::PushedPeople pushed {world};
    eacp::Vector<Appearance> unmoved;
    eacp::Vector<Appearance> shown;
    std::optional<blendiny::Movement::Walker> player;
    double seconds = 0.0;
};
} // namespace PedestriansTests
