#include "GroundLevels.h"

#include <blendiny/Shapes/GroundMesh.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Movement
{
namespace
{
constexpr auto centimetresPerMetre = 100;
constexpr auto tileCentimetres = World::TileKey::sizeInMetres * centimetresPerMetre;

// Closes the gaps where a corner of one triangle rests on another's edge.
constexpr auto edgeToleranceInSquareCentimetres = 0.015;

int tileCoordinate(float metres)
{
    return (int) std::floor(metres / (double) World::TileKey::sizeInMetres);
}

double centimetresIntoTile(float metres, int tile)
{
    auto origin = (double) tile * World::TileKey::sizeInMetres;
    return (metres - origin) * centimetresPerMetre;
}

std::int32_t toWholeCentimetres(float metres)
{
    return (std::int32_t) std::lround(metres * centimetresPerMetre);
}
} // namespace

std::int64_t GroundLevels::Triangle::doubledArea() const
{
    auto& [a, b, c] = corners;

    return (std::int64_t) (b.x - a.x) * (c.z - a.z)
           - (std::int64_t) (b.z - a.z) * (c.x - a.x);
}

bool GroundLevels::Triangle::contains(PointInCentimetres point) const
{
    auto isInsideEdge = [&](const Corner& from, const Corner& to)
    {
        return (to.x - from.x) * (point.z - from.z)
                   - (to.z - from.z) * (point.x - from.x)
               >= -edgeToleranceInSquareCentimetres;
    };

    auto& [a, b, c] = corners;
    return isInsideEdge(a, b) && isInsideEdge(b, c) && isInsideEdge(c, a);
}

void GroundLevels::TileGround::add(const World::GroundLayer& layer)
{
    auto ground = GroundLevel {layer.surface, Shapes::groundLevelOf(layer.surface)};

    auto cornerAt = [&](int index)
    {
        auto point = layer.points[(int) layer.triangleIndices[index]];
        return Corner {toWholeCentimetres(point.x), toWholeCentimetres(point.z)};
    };

    triangles.reserve(triangles.size() + layer.triangleIndices.size() / 3);

    for (auto first = 0; first + 2 < layer.triangleIndices.size(); first += 3)
    {
        auto triangle = Triangle {
            {cornerAt(first), cornerAt(first + 1), cornerAt(first + 2)}, ground};

        auto area = triangle.doubledArea();

        if (area == 0)
            continue;

        if (area < 0)
            std::swap(triangle.corners[1], triangle.corners[2]);

        triangles.add(triangle);
    }
}

int GroundLevels::TileGround::cellCoordinate(double centimetres)
{
    constexpr auto cellCentimetres = (double) tileCentimetres / cellsPerSide;
    auto cell = std::floor(centimetres / cellCentimetres);
    return (int) std::clamp(cell, 0.0, cellsPerSide - 1.0);
}

GroundLevels::CellRange
    GroundLevels::TileGround::cellsTouching(const Triangle& triangle)
{
    auto& [a, b, c] = triangle.corners;
    auto [left, right] = std::minmax({a.x, b.x, c.x});
    auto [top, bottom] = std::minmax({a.z, b.z, c.z});

    // The edge tolerance stretches a sliver well beyond its corners.
    auto stretch =
        2.0 * edgeToleranceInSquareCentimetres / (double) triangle.doubledArea();
    auto marginX = stretch * (right - left);
    auto marginZ = stretch * (bottom - top);

    return {cellCoordinate(left - marginX),
            cellCoordinate(right + marginX),
            cellCoordinate(top - marginZ),
            cellCoordinate(bottom + marginZ)};
}

void GroundLevels::TileGround::buildIndex()
{
    std::stable_sort(triangles.begin(),
                     triangles.end(),
                     [](const Triangle& a, const Triangle& b)
                     { return a.ground.level > b.ground.level; });

    auto forEachCell = [&](auto&& visit)
    {
        for (auto index = 0; index < triangles.size(); ++index)
        {
            auto cells = cellsTouching(triangles[index]);

            for (auto row = cells.firstRow; row <= cells.lastRow; ++row)
                for (auto column = cells.firstColumn; column <= cells.lastColumn;
                     ++column)
                    visit(row * cellsPerSide + column, index);
        }
    };

    forEachCell([&](int cell, int) { ++cellStarts[cell + 1]; });

    for (auto cell = 0; cell < numCells; ++cell)
        cellStarts[cell + 1] += cellStarts[cell];

    cellTriangles.resize(cellStarts.back());
    auto nextInCell = cellStarts;

    forEachCell([&](int cell, int index)
                { cellTriangles[nextInCell[cell]++] = index; });
}

std::optional<GroundLevel>
    GroundLevels::TileGround::levelAt(PointInCentimetres point) const
{
    auto cell = cellCoordinate(point.z) * cellsPerSide + cellCoordinate(point.x);

    for (auto entry = cellStarts[cell]; entry < cellStarts[cell + 1]; ++entry)
    {
        auto& triangle = triangles[cellTriangles[entry]];

        if (triangle.contains(point))
            return triangle.ground;
    }

    return {};
}

GroundLevels::GroundLevels(const eacp::Vector<World::Tile>& tiles,
                           const eacp::Vector<World::Tile>& districtGround)
{
    for (auto* source: {&tiles, &districtGround})
        for (auto& tile: *source)
            for (auto& layer: tile.ground)
                tileGrounds[tile.key].add(layer);

    for (auto& [key, ground]: tileGrounds)
        ground.buildIndex();
}

std::optional<GroundLevel> GroundLevels::levelAt(World::PointXZ point) const
{
    auto key = World::TileKey {tileCoordinate(point.x), tileCoordinate(point.z)};
    auto found = tileGrounds.find(key);

    if (found == tileGrounds.end())
        return {};

    return found->second.levelAt(
        {centimetresIntoTile(point.x, key.i), centimetresIntoTile(point.z, key.j)});
}
} // namespace blendiny::Movement
