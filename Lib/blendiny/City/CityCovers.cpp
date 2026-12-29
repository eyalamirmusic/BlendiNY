// Distances are from city/pavement.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
#include "CityCovers.h"

#include <blendiny/Shapes/RoadwayMap.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>

namespace blendiny::City
{
using World::PointXZ;

namespace
{
struct Kerb
{
    PointXZ from;
    PointXZ to;
};

// Of sidewalks, relative to the tile's origin.
eacp::Vector<Kerb> kerbsOf(const World::Tile& tile)
{
    auto kerbs = eacp::Vector<Kerb> {};

    for (auto& layer: tile.ground)
        if (layer.surface == (int) World::Surface::Flags)
            for (auto index = 0; index + 1 < layer.skirtIndices.size(); index += 2)
                kerbs.add({layer.points[(int) layer.skirtIndices[index]],
                           layer.points[(int) layer.skirtIndices[index + 1]]});

    return kerbs;
}

float distanceTo(const Kerb& kerb, PointXZ point)
{
    auto alongX = kerb.to.x - kerb.from.x;
    auto alongZ = kerb.to.z - kerb.from.z;
    auto x = point.x - kerb.from.x;
    auto z = point.z - kerb.from.z;
    auto squaredLength = alongX * alongX + alongZ * alongZ;
    auto share = 0.f;

    if (squaredLength > 0.f)
        share = std::clamp((x * alongX + z * alongZ) / squaredLength, 0.f, 1.f);

    return std::hypot(x - share * alongX, z - share * alongZ);
}

// In world metres. The lines go on across the gaps between their dashes.
bool isOnHighwayLane(const World::RoadMarking& marking, PointXZ point)
{
    constexpr auto reachPastEnd = 6.48f;
    constexpr auto reachAcross = 3.39f;

    if (marking.type != World::MarkingType::SolidLine)
        return false;

    auto along = World::localZAxis(marking.yaw);
    auto x = point.x - marking.centre.x;
    auto z = point.z - marking.centre.z;

    return std::abs(x * along.x + z * along.z) < marking.length * 0.5f + reachPastEnd
           && std::abs(x * along.z - z * along.x) < reachAcross;
}

// Whether all of the cover and the patch around it lies on the road.
bool liesWithin(const Shapes::RoadwayMap& road, PointXZ middle)
{
    constexpr auto patchRadius = 0.64f;
    constexpr auto diagonal = patchRadius * 0.7071f;

    for (auto [x, z]: {PointXZ {0.f, 0.f},
                       PointXZ {patchRadius, 0.f},
                       PointXZ {-patchRadius, 0.f},
                       PointXZ {0.f, patchRadius},
                       PointXZ {0.f, -patchRadius},
                       PointXZ {diagonal, diagonal},
                       PointXZ {-diagonal, diagonal},
                       PointXZ {diagonal, -diagonal},
                       PointXZ {-diagonal, -diagonal}})
        if (!road.contains({middle.x + x, middle.z + z}))
            return false;

    return true;
}
} // namespace

eacp::Vector<Render::CutCell> cityCoversOf(const World::Tile& tile,
                                           const Render::CellCovers& covers)
{
    constexpr auto toTileBorder = 0.65f;
    constexpr auto farthest = (float) World::TileKey::sizeInMetres - toTileBorder;

    static constexpr auto toKerb = 0.786f;

    auto cells = eacp::Vector<Render::CutCell> {};
    auto kerbs = kerbsOf(tile);

    // Highways and piers, where the original has no covers either.
    if (kerbs.empty())
        return cells;

    auto asphalt = Shapes::RoadwayMap {tile, false};
    auto cobbles = Shapes::RoadwayMap {tile, true};
    auto origin = tile.key.origin();

    for (auto& cover:
         covers.coversBetween({origin.x + toTileBorder, origin.z + toTileBorder},
                              {origin.x + farthest, origin.z + farthest}))
    {
        auto world = PointXZ {cover.middle.x, cover.middle.y};
        auto middle = PointXZ {world.x - origin.x, world.z - origin.z};

        auto isTooClose = [&](const Kerb& kerb)
        { return distanceTo(kerb, middle) <= toKerb; };
        auto isOnLane = [&](const World::RoadMarking& marking)
        { return isOnHighwayLane(marking, world); };

        if (liesWithin(asphalt, middle) && !cobbles.contains(middle)
            && std::ranges::none_of(kerbs, isTooClose)
            && std::ranges::none_of(tile.roadMarkings, isOnLane))
            cells.add(cover.cell);
    }

    return cells;
}
} // namespace blendiny::City
