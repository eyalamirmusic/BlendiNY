#include "Landmarks.h"
#include "TierStack.h"

#include <blendiny/World/Surface.h>

#include <cmath>

namespace blendiny::Landmarks
{
namespace
{
using World::PointXZ;
using World::Ring;

constexpr auto tileSide = (float) World::TileKey::sizeInMetres;

PointXZ inWholeCentimetres(PointXZ point)
{
    return {std::round(point.x * 100.f) / 100.f,
            std::round(point.z * 100.f) / 100.f};
}

// The part of a convex ring where metresInside is not negative.
template <typename MetresInside>
Ring cutAlong(const Ring& ring, const MetresInside& metresInside)
{
    auto kept = Ring {};

    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto fromInside = metresInside(from);
        auto toInside = metresInside(to);

        if (fromInside >= 0.f)
            kept.add(from);

        if ((fromInside > 0.f && toInside < 0.f)
            || (fromInside < 0.f && toInside > 0.f))
        {
            auto share = fromInside / (fromInside - toInside);
            kept.add(
                {std::lerp(from.x, to.x, share), std::lerp(from.z, to.z, share)});
        }
    }

    return kept;
}

Ring cutToTile(Ring ring)
{
    ring = cutAlong(ring, [](PointXZ point) { return point.x; });
    ring = cutAlong(ring, [](PointXZ point) { return point.z; });
    ring = cutAlong(ring, [](PointXZ point) { return tileSide - point.x; });
    return cutAlong(ring, [](PointXZ point) { return tileSide - point.z; });
}

bool runsAlongTileBorder(PointXZ from, PointXZ to)
{
    auto isOnBorder = [](float a, float b)
    { return a == b && (a == 0.f || a == tileSide); };

    return isOnBorder(from.x, to.x) || isOnBorder(from.z, to.z);
}

void addConvex(World::GroundLayer& layer, const Ring& ring)
{
    auto first = (std::uint32_t) layer.points.size();
    auto numCorners = (std::uint32_t) ring.size();
    layer.points.addFrom(ring);

    for (auto corner = 2u; corner < numCorners; ++corner)
        layer.triangleIndices.add({first, first + corner - 1, first + corner});

    for (auto corner = 0u; corner < numCorners; ++corner)
    {
        auto next = (corner + 1) % numCorners;

        // Kerbs run against the winding of their triangles, as in the archive.
        if (!runsAlongTileBorder(ring[(int) corner], ring[(int) next]))
            layer.skirtIndices.add({first + next, first + corner});
    }
}
} // namespace

void addPaving(World::Tile& tile)
{
    auto origin = tile.key.origin();
    auto layer = World::GroundLayer {};
    layer.surface = (int) World::Surface::Stone;

    for (auto& landmark: allLandmarks())
        for (auto& ring: landmark.paving)
        {
            auto inTile = Ring {};

            for (auto corner: Towers::wound(ring))
            {
                auto [x, z] = landmark.frame.toWorld(corner);
                inTile.add({x - origin.x, z - origin.z});
            }

            auto part = cutToTile(std::move(inTile));

            for (auto& corner: part)
                corner = inWholeCentimetres(corner);

            if (part.size() > 2)
                addConvex(layer, part);
        }

    if (!layer.points.empty())
        tile.ground.add(std::move(layer));
}
} // namespace blendiny::Landmarks
