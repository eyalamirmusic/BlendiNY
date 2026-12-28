#pragma once

#include <blendiny/Movement/Footprints.h>
#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/Sound/Ambience.h>
#include <blendiny/Sound/Listener.h>
#include <blendiny/Sound/WalkingSteps.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Terrain.h>

#include <map>
#include <optional>
#include <unordered_map>

namespace blendiny::Surroundings
{
// What the ground at and around a point is, from 0 to 1.
struct Place
{
    float park = 0.f;
    float water = 0.f;

    // Empty without water, or over it.
    std::optional<World::PointXZ> nearestWater;

    // The water is a river, not a pond.
    bool nearRiver = false;
};

struct StreetSides
{
    // How closely building walls stand all around, from 0 to 1.
    float facades = 0.f;

    // Points at the trees, and is longest, below 1, when they are all one way.
    World::PointXZ trees;
};

// What the player hears of the city around them. Safe to query from several
// threads at once.
class CitySurroundings
{
public:
    struct Sources
    {
        const Movement::GroundLevels& ground;

        // Of the tiles' buildings and the untiled ones.
        const Movement::Footprints& footprints;

        const World::Terrain& terrain;
        const World::Soho& soho;
        eacp::Span<const World::Tile> tiles;
        eacp::Span<const World::Building> untiledBuildings;
    };

    // The ground, footprints and terrain must outlive this.
    explicit CitySurroundings(const Sources& sources);

    Place placeAt(World::PointXZ point) const;

    // What a step there sounds like: concrete where nothing else is known.
    Sound::FootstepClip underfootAt(World::PointXZ point) const;

    // Ignores buildings whose roofs are below the ears.
    StreetSides streetSidesAt(const eacp::Maths::Vec3& ears) const;

    // Sets park, water, waterPan, nearRiver, treePan and facades. Set yaw,
    // flyingHeight, underground and quiet first. `body` is the player's position,
    // not the camera's.
    void describe(Sound::SoundInputs& inputs,
                  const Sound::Listener& listener,
                  World::PointXZ body) const;

private:
    struct Crown
    {
        World::PointXZ position;
        float strength = 0.f;
    };

    using Walls = eacp::Vector<const Movement::Footprint*>;

    void addRoof(const World::Building& building);
    bool isInSoho(World::PointXZ point) const;
    bool isOpenRiver(World::PointXZ point) const;
    Walls wallsNear(const eacp::Maths::Vec3& ears) const;
    World::PointXZ directionOfTrees(World::PointXZ ears, const Walls& walls) const;

    const Movement::GroundLevels& ground;
    const Movement::Footprints& footprints;
    const World::Terrain& terrain;

    // Every tile has an entry, with or without trees.
    std::map<World::TileKey, eacp::Vector<Crown>> crowns;

    // World heights by BIN; the highest where buildings share one.
    std::unordered_map<int, float> roofs;

    std::optional<Movement::PlanBounds> sohoBounds;

    // The roads of SoHo's north-south streets.
    eacp::Vector<Movement::PlanBounds> cobbledRoads;
};
} // namespace blendiny::Surroundings
