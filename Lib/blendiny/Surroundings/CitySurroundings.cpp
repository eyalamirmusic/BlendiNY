#include "CitySurroundings.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace blendiny::Surroundings
{
using Movement::Footprint;
using Movement::PlanBounds;
using World::PointXZ;
using World::Surface;

namespace
{
constexpr auto metresOfTreeHearing = 26.f;

PointXZ operator+(PointXZ a, PointXZ b)
{
    return {a.x + b.x, a.z + b.z};
}

PointXZ operator-(PointXZ a, PointXZ b)
{
    return {a.x - b.x, a.z - b.z};
}

PointXZ operator*(PointXZ a, float scale)
{
    return {a.x * scale, a.z * scale};
}

float cross(PointXZ a, PointXZ b)
{
    return a.x * b.z - a.z * b.x;
}

World::TileKey tileAround(PointXZ point)
{
    auto coordinate = [](float metres)
    { return (int) std::floor(metres / World::TileKey::sizeInMetres); };

    return {coordinate(point.x), coordinate(point.z)};
}

float parkOf(Surface surface)
{
    switch (surface)
    {
        case Surface::Park:
        case Surface::Turf:
            return 1.f;
        case Surface::Trail:
            return 0.824f;
        case Surface::Sand:
            return 0.617f;
        case Surface::Playing:
            return 0.45f;
        default:
            return 0.f;
    }
}

Sound::FootstepClip footstepOn(Surface surface)
{
    switch (surface)
    {
        case Surface::Asphalt:
            return &Sound::Footsteps::road;
        case Surface::Stone:
            return &Sound::Footsteps::stone;
        case Surface::Park:
        case Surface::Turf:
            return &Sound::Footsteps::grass;
        case Surface::Trail:
            return &Sound::Footsteps::gravel;
        case Surface::Sand:
            return &Sound::Footsteps::sand;
        default:
            return &Sound::Footsteps::concrete;
    }
}

// How far along `step` the first wall stands, or 1 if none does.
float shareBeforeWall(PointXZ from,
                      PointXZ step,
                      eacp::Span<const Footprint* const> walls)
{
    constexpr auto parallelLimit = 1.e-6f;
    constexpr auto shareTooClose = 0.003f;

    auto end = from + step;
    auto path = PlanBounds {from, from}.joinedWith({end, end});
    auto share = 1.f;

    for (auto* building: walls)
    {
        auto& bounds = building->bounds;

        if (bounds.lowest.x > path.highest.x || bounds.highest.x < path.lowest.x
            || bounds.lowest.z > path.highest.z || bounds.highest.z < path.lowest.z)
            continue;

        auto previous = building->outline.back();

        for (auto corner: building->outline)
        {
            auto edge = corner - previous;
            auto toEdge = previous - from;
            auto turn = cross(step, edge);
            previous = corner;

            if (std::abs(turn) < parallelLimit)
                continue;

            auto alongStep = cross(toEdge, edge) / turn;
            auto alongEdge = cross(toEdge, step) / turn;

            if (alongStep > shareTooClose && alongStep < share && alongEdge >= 0.f
                && alongEdge <= 1.f)
                share = alongStep;
        }
    }

    return share;
}

float closenessOfWalls(PointXZ ears, eacp::Span<const Footprint* const> walls)
{
    constexpr auto metresOfReflection = 36.f;
    constexpr PointXZ directions[] = {{1.f, 0.f},
                                      {-1.f, 0.f},
                                      {0.f, 1.f},
                                      {0.f, -1.f},
                                      {0.707f, 0.707f},
                                      {-0.707f, 0.707f},
                                      {0.707f, -0.707f},
                                      {-0.707f, -0.707f}};

    auto total = 0.f;

    for (auto direction: directions)
        total += 1.f - shareBeforeWall(ears, direction * metresOfReflection, walls);

    return total / (float) std::size(directions);
}

bool hearsTheStreet(const Sound::SoundInputs& inputs)
{
    constexpr auto highestFlight = 9.f;
    constexpr auto deepestStation = 0.2f;
    constexpr auto quietestRoom = 0.5f;

    if (inputs.underground >= deepestStation)
        return false;

    return inputs.flyingHeight ? *inputs.flyingHeight < highestFlight
                               : inputs.quiet < quietestRoom;
}
} // namespace

CitySurroundings::CitySurroundings(const Sources& sources)
    : ground(sources.ground)
    , footprints(sources.footprints)
    , terrain(sources.terrain)
{
    constexpr auto leastStrength = 0.21f;

    for (auto& tile: sources.tiles)
    {
        auto& tileCrowns = crowns[tile.key];
        tileCrowns.reserve(tileCrowns.size() + tile.trees.size());

        for (auto& tree: tile.trees)
        {
            auto diameter = tree.trunkDiameter.value_or(0.f);
            auto strength = leastStrength + std::min(1.f, diameter * 2.f);
            tileCrowns.add({tree.position, strength});
        }

        for (auto& building: tile.buildings)
            addRoof(building);
    }

    for (auto& building: sources.untiledBuildings)
        addRoof(building);

    auto& acrossX = sources.soho.northSouthStreets;
    auto& acrossZ = sources.soho.eastWestStreets;

    if (!acrossX.empty() && !acrossZ.empty())
        sohoBounds =
            PlanBounds {{acrossX.front().centre - acrossX.front().halfWidth,
                         acrossZ.front().centre - acrossZ.front().halfWidth},
                        {acrossX.back().centre + acrossX.back().halfWidth,
                         acrossZ.back().centre + acrossZ.back().halfWidth}};

    if (!sohoBounds)
        return;

    for (auto& street: acrossX)
    {
        auto halfRoad = street.halfWidth - World::Soho::northSouthPavementWidth;
        cobbledRoads.add(
            PlanBounds {{street.centre - halfRoad, sohoBounds->lowest.z},
                        {street.centre + halfRoad, sohoBounds->highest.z}});
    }
}

void CitySurroundings::addRoof(const World::Building& building)
{
    auto bounds = PlanBounds::of(building.outline);
    auto middle = (bounds.lowest + bounds.highest) * 0.5f;
    auto roof = terrain.heightAt(middle) + building.height;

    auto [entry, isNew] = roofs.try_emplace(building.bin, roof);

    if (!isNew)
        entry->second = std::max(entry->second, roof);
}

bool CitySurroundings::isInSoho(PointXZ point) const
{
    return sohoBounds && sohoBounds->contains(point);
}

// The tiles have no ground under the rivers, only under ponds.
bool CitySurroundings::isOpenRiver(PointXZ point) const
{
    constexpr auto highestWaterline = 0.71f;

    return crowns.contains(tileAround(point)) && !ground.levelAt(point)
           && terrain.heightAt(point) < highestWaterline;
}

Place CitySurroundings::placeAt(PointXZ point) const
{
    constexpr auto metresAround = 20.f;
    constexpr PointXZ around[] = {{metresAround, 0.f},
                                  {-metresAround, 0.f},
                                  {0.f, metresAround},
                                  {0.f, -metresAround}};

    constexpr auto waterOverPond = 0.876f;
    constexpr auto waterBeside = 0.647f;
    constexpr auto parkBeside = 0.497f;
    constexpr auto highestBank = 4.8f;

    auto place = Place {};

    if (isInSoho(point))
        return place;

    if (auto here = ground.levelAt(point))
    {
        auto surface = (Surface) here->surface;
        place.park = parkOf(surface);

        if (surface == Surface::Water)
            place.water = waterOverPond;
    }

    auto isLow = terrain.heightAt(point) < highestBank;

    for (auto offset: around)
    {
        auto neighbour = point + offset;
        auto there = ground.levelAt(neighbour);
        auto isRiver = isLow && isOpenRiver(neighbour);
        auto isPond = there && there->surface == (int) Surface::Water;

        if (isRiver)
            place.nearRiver = true;

        if ((isRiver || isPond) && place.water < waterBeside)
        {
            place.water = waterBeside;
            place.nearestWater = neighbour;
        }

        if (there
            && (there->surface == (int) Surface::Park
                || there->surface == (int) Surface::Trail))
            place.park = std::max(place.park, parkBeside);
    }

    return place;
}

Sound::FootstepClip CitySurroundings::underfootAt(PointXZ point) const
{
    for (auto& road: cobbledRoads)
        if (road.contains(point))
            return &Sound::Footsteps::stone;

    auto here = ground.levelAt(point);
    return here ? footstepOn((Surface) here->surface) : &Sound::Footsteps::concrete;
}

CitySurroundings::Walls
    CitySurroundings::wallsNear(const eacp::Maths::Vec3& ears) const
{
    constexpr auto metresToFarthestWall = 36.f;

    auto walls = footprints.buildingsNear({ears.x, ears.z}, metresToFarthestWall);

    auto isBelowEars = [&](const Footprint* building)
    {
        auto roof = roofs.find(building->bin);
        return roof != roofs.end() && roof->second < ears.y;
    };

    walls.eraseIf(isBelowEars);
    return walls;
}

PointXZ CitySurroundings::directionOfTrees(PointXZ ears, const Walls& walls) const
{
    constexpr auto reachSquared = metresOfTreeHearing * metresOfTreeHearing;
    constexpr auto weakestPower = 0.012f;
    constexpr auto neverScreenedSquared = 4.f;
    constexpr auto unscreenedShare = 0.984f;
    constexpr auto softeningSquared = 10.f;
    constexpr auto powerOfNoTrees = 0.23f;

    constexpr auto reach = PointXZ {metresOfTreeHearing, metresOfTreeHearing};
    auto first = tileAround(ears - reach);
    auto last = tileAround(ears + reach);

    auto direction = PointXZ {};
    auto totalPower = 0.f;

    auto hear = [&](const Crown& crown)
    {
        auto toTree = crown.position - ears;
        auto squared = toTree.x * toTree.x + toTree.z * toTree.z;

        if (squared >= reachSquared)
            return;

        auto edge = 1.f - squared / reachSquared;
        auto power = crown.strength * edge * edge / (1.f + 0.009f * squared);

        if (power < weakestPower)
            return;

        if (squared > neverScreenedSquared
            && shareBeforeWall(ears, toTree, walls) < unscreenedShare)
            return;

        totalPower += power;
        direction =
            direction + toTree * (power / std::sqrt(squared + softeningSquared));
    };

    for (auto i = first.i; i <= last.i; ++i)
    {
        for (auto j = first.j; j <= last.j; ++j)
        {
            auto tile = crowns.find({i, j});

            if (tile != crowns.end())
                for (auto& crown: tile->second)
                    hear(crown);
        }
    }

    return direction * (1.f / (totalPower + powerOfNoTrees));
}

StreetSides CitySurroundings::streetSidesAt(const eacp::Maths::Vec3& ears) const
{
    auto walls = wallsNear(ears);
    auto position = PointXZ {ears.x, ears.z};

    return {closenessOfWalls(position, walls), directionOfTrees(position, walls)};
}

void CitySurroundings::describe(Sound::SoundInputs& inputs,
                                const Sound::Listener& listener,
                                PointXZ body) const
{
    constexpr auto waterPanRule = Sound::PanRule {.width = 0.86f, .softening = 4.f};

    auto ears = listener.getPosition();
    auto place = placeAt(body);

    inputs.park = place.park;
    inputs.water = place.water;
    inputs.nearRiver = place.nearRiver;
    inputs.waterPan.reset();

    if (auto water = place.nearestWater)
        inputs.waterPan = listener.panTo({water->x, ears.y, water->z}, waterPanRule);

    auto sides = hearsTheStreet(inputs) ? streetSidesAt(ears) : StreetSides {};

    inputs.facades = sides.facades;
    inputs.treePan = std::clamp(sides.trees.x * std::cos(inputs.yaw)
                                    + sides.trees.z * std::sin(inputs.yaw),
                                -1.f,
                                1.f);
}
} // namespace blendiny::Surroundings
