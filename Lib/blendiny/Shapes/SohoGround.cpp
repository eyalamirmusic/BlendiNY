#include "SohoGround.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>

namespace blendiny::Shapes
{
namespace
{
constexpr auto roadSurface = 0;
constexpr auto pavementSurface = 1;

constexpr auto tileCentimetres = World::TileKey::sizeInMetres * 100;

int toCentimetres(float metres)
{
    return (int) std::lround(metres * 100.f);
}

int tileIndexAt(int centimetres)
{
    return (int) std::floor((double) centimetres / tileCentimetres);
}

// A stretch of one axis that lies in a single tile, in world centimetres.
struct Band
{
    int start = 0;
    int end = 0;
    bool isRoad = false;
    bool isCobbled = false;
};

using Bands = eacp::Vector<Band>;

void addSplitByTile(Bands& bands, Band band)
{
    while (band.start < band.end)
    {
        auto tileEnd = (tileIndexAt(band.start) + 1) * tileCentimetres;
        auto end = std::min(band.end, tileEnd);
        bands.add({band.start, end, band.isRoad, band.isCobbled});
        band.start = end;
    }
}

Bands bandsAcross(const eacp::Vector<World::SohoStreet>& streets,
                  float pavementWidth)
{
    auto bands = Bands {};

    if (streets.empty())
        return bands;

    auto& first = streets[0];
    auto& last = streets[streets.size() - 1];
    auto position = toCentimetres(first.centre - first.halfWidth);

    for (auto& street: streets)
    {
        auto halfRoad = street.halfWidth - pavementWidth;
        auto roadStart = toCentimetres(street.centre - halfRoad);
        auto roadEnd = toCentimetres(street.centre + halfRoad);

        addSplitByTile(bands, {position, roadStart, false});
        addSplitByTile(bands, {roadStart, roadEnd, true, street.isCobbled});
        position = roadEnd;
    }

    auto districtEnd = toCentimetres(last.centre + last.halfWidth);
    addSplitByTile(bands, {position, districtEnd, false});
    return bands;
}

bool isRoadAt(const Bands& bands, int index)
{
    return index >= 0 && index < bands.size() && bands[index].isRoad;
}

bool isBetweenRoads(const Bands& bands, int index)
{
    auto band = bands.begin() + index;
    return !band->isRoad
           && std::any_of(bands.begin(), band, std::mem_fn(&Band::isRoad))
           && std::any_of(band, bands.end(), std::mem_fn(&Band::isRoad));
}

World::GroundLayer& layerFor(World::Tile& tile, int surface, bool isCobbled)
{
    for (auto& layer: tile.ground)
        if (layer.surface == surface && layer.isCobbled == isCobbled)
            return layer;

    auto layer = World::GroundLayer {};
    layer.surface = surface;
    layer.isCobbled = isCobbled;
    layer.isSohoStone = surface == pavementSurface;
    tile.ground.add(layer);
    return tile.ground[tile.ground.size() - 1];
}

struct Corners
{
    std::uint32_t northWest = 0;
    std::uint32_t southWest = 0;
    std::uint32_t southEast = 0;
    std::uint32_t northEast = 0;
};

Corners addRectangle(World::GroundLayer& layer,
                     World::TileKey key,
                     const Band& column,
                     const Band& row)
{
    auto inTile = [](int centimetres, int tileIndex)
    { return (float) (centimetres - tileIndex * tileCentimetres) / 100.f; };

    auto west = inTile(column.start, key.i);
    auto east = inTile(column.end, key.i);
    auto north = inTile(row.start, key.j);
    auto south = inTile(row.end, key.j);

    auto first = (std::uint32_t) layer.points.size();
    auto corners = Corners {first, first + 1, first + 2, first + 3};

    layer.points.add({west, north});
    layer.points.add({west, south});
    layer.points.add({east, south});
    layer.points.add({east, north});

    for (auto index: {corners.northWest,
                      corners.southWest,
                      corners.southEast,
                      corners.northWest,
                      corners.southEast,
                      corners.northEast})
        layer.triangleIndices.add(index);

    return corners;
}

// Kerbs run against the winding of their triangles, as in the archive.
void addKerbs(World::GroundLayer& layer,
              const Corners& corners,
              const Bands& columns,
              int column,
              const Bands& rows,
              int row)
{
    auto addKerb = [&](std::uint32_t from, std::uint32_t to)
    {
        layer.skirtIndices.add(from);
        layer.skirtIndices.add(to);
    };

    if (isRoadAt(columns, column - 1))
        addKerb(corners.southWest, corners.northWest);

    if (isRoadAt(rows, row + 1))
        addKerb(corners.southEast, corners.southWest);

    if (isRoadAt(columns, column + 1))
        addKerb(corners.northEast, corners.southEast);

    if (isRoadAt(rows, row - 1))
        addKerb(corners.northWest, corners.northEast);
}
} // namespace

eacp::Vector<World::Tile> sohoGround(const World::Soho& soho)
{
    auto columns =
        bandsAcross(soho.northSouthStreets, World::Soho::northSouthPavementWidth);
    auto rows =
        bandsAcross(soho.eastWestStreets, World::Soho::eastWestPavementWidth);
    auto tiles = std::map<World::TileKey, World::Tile> {};

    for (auto column = 0; column < columns.size(); ++column)
    {
        for (auto row = 0; row < rows.size(); ++row)
        {
            auto isRoad = columns[column].isRoad || rows[row].isRoad;
            auto key = World::TileKey {tileIndexAt(columns[column].start),
                                       tileIndexAt(rows[row].start)};

            auto& tile = tiles[key];
            tile.key = key;

            auto isCobbled =
                (columns[column].isCobbled && isBetweenRoads(rows, row))
                || (rows[row].isCobbled && isBetweenRoads(columns, column));
            auto& layer =
                layerFor(tile, isRoad ? roadSurface : pavementSurface, isCobbled);
            auto corners = addRectangle(layer, key, columns[column], rows[row]);

            if (!isRoad)
                addKerbs(layer, corners, columns, column, rows, row);
        }
    }

    auto result = eacp::Vector<World::Tile> {};
    result.reserve((int) tiles.size());

    for (auto& [key, tile]: tiles)
        result.add(std::move(tile));

    return result;
}
} // namespace blendiny::Shapes
