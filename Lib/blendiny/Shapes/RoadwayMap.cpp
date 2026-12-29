#include "RoadwayMap.h"

#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Shapes
{
namespace
{
constexpr auto roadwayCellsPerSide = 20;
constexpr auto roadwayCellSize =
    (float) World::TileKey::sizeInMetres / roadwayCellsPerSide;

// Positive when `point` lies towards -z from the way from `from` to `to`, seen with x
// to the right.
float sideOf(World::PointXZ from, World::PointXZ to, World::PointXZ point)
{
    return (to.z - from.z) * (point.x - from.x)
           - (to.x - from.x) * (point.z - from.z);
}
} // namespace

RoadwayMap::RoadwayMap(const World::Tile& tile, bool ofCobbles)
    : cells(roadwayCellsPerSide * roadwayCellsPerSide)
{
    for (auto& layer: tile.ground)
        if (layer.surface == (int) World::Surface::Asphalt
            && layer.isCobbled == ofCobbles)
            add(layer);
}

bool RoadwayMap::contains(World::PointXZ point) const
{
    auto holdsPoint = [&](int triangle)
    { return isInside(triangles[triangle], point); };

    return std::ranges::any_of(
        cells[cellIndexOf(point.z) * roadwayCellsPerSide + cellIndexOf(point.x)],
        holdsPoint);
}

// The outer cells also hold what lies beyond the tile.
int RoadwayMap::cellIndexOf(float position)
{
    auto index = (int) std::floor(position / roadwayCellSize);
    return std::clamp(index, 0, roadwayCellsPerSide - 1);
}

bool RoadwayMap::isInside(const Triangle& corners, World::PointXZ point)
{
    return sideOf(corners[0], corners[1], point) >= 0.f
           && sideOf(corners[1], corners[2], point) >= 0.f
           && sideOf(corners[2], corners[0], point) >= 0.f;
}

void RoadwayMap::add(const World::GroundLayer& layer)
{
    for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
    {
        auto cornerAt = [&](int corner)
        { return layer.points[(int) layer.triangleIndices[first + corner]]; };

        auto triangle = Triangle {cornerAt(0), cornerAt(1), cornerAt(2)};

        if (sideOf(triangle[0], triangle[1], triangle[2]) <= 0.f)
            std::swap(triangle[1], triangle[2]);

        add(triangle);
    }
}

void RoadwayMap::add(const Triangle& triangle)
{
    auto [left, right] = std::minmax({triangle[0].x, triangle[1].x, triangle[2].x});
    auto [top, bottom] = std::minmax({triangle[0].z, triangle[1].z, triangle[2].z});

    for (auto row = cellIndexOf(top); row <= cellIndexOf(bottom); ++row)
        for (auto column = cellIndexOf(left); column <= cellIndexOf(right); ++column)
            cells[row * roadwayCellsPerSide + column].add(triangles.size());

    triangles.add(triangle);
}
} // namespace blendiny::Shapes
