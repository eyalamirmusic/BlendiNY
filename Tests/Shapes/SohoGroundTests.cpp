#include <blendiny/Shapes/SohoGround.h>
#include <blendiny/World/Terrain.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

using namespace nano;
using namespace blendiny;

namespace SohoGroundTests
{
constexpr auto roadSurface = 0;
constexpr auto pavementSurface = 1;
constexpr auto baseLandSurface = 2;

struct Point
{
    double x = 0.0;
    double z = 0.0;
};

using Polygon = eacp::Vector<Point>;

struct Box
{
    constexpr double area() const { return (east - west) * (south - north); }

    double west = 0.0;
    double east = 0.0;
    double north = 0.0;
    double south = 0.0;
};

constexpr auto district = Box {-162.2, 172.2, -324.0, 144.0};

struct Triangle
{
    int surface = 0;
    std::array<Point, 3> corners;
};

struct Edge
{
    int surface = 0;
    Point from;
    Point to;
};

// Positive when a, b, c wind as the archive's triangles do.
double windingArea(Point a, Point b, Point c)
{
    return ((b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z)) / 2.0;
}

Point worldPoint(const World::Tile& tile,
                 const World::GroundLayer& layer,
                 std::uint32_t index)
{
    auto origin = tile.key.origin();
    auto& point = layer.points[(int) index];
    return {(double) origin.x + (double) point.x,
            (double) origin.z + (double) point.z};
}

eacp::Vector<Triangle> trianglesOf(const World::Tile& tile)
{
    auto triangles = eacp::Vector<Triangle> {};

    for (auto& layer: tile.ground)
    {
        auto corner = [&](int index)
        { return worldPoint(tile, layer, layer.triangleIndices[index]); };

        for (auto index = 0; index < layer.triangleIndices.size(); index += 3)
            triangles.add({layer.surface,
                           {corner(index), corner(index + 1), corner(index + 2)}});
    }

    return triangles;
}

eacp::Vector<Edge> kerbsOf(const World::Tile& tile)
{
    auto kerbs = eacp::Vector<Edge> {};

    for (auto& layer: tile.ground)
    {
        auto end = [&](int index)
        { return worldPoint(tile, layer, layer.skirtIndices[index]); };

        for (auto index = 0; index < layer.skirtIndices.size(); index += 2)
            kerbs.add({layer.surface, end(index), end(index + 1)});
    }

    return kerbs;
}

template <typename Distance>
Polygon clipped(const Polygon& polygon, Distance&& distanceInside)
{
    auto result = Polygon {};

    for (auto index = 0; index < polygon.size(); ++index)
    {
        auto& a = polygon[index];
        auto& b = polygon[(index + 1) % polygon.size()];
        auto insideA = distanceInside(a);
        auto insideB = distanceInside(b);

        if (insideA >= 0.0)
            result.add(a);

        if ((insideA >= 0.0) != (insideB >= 0.0))
        {
            auto t = insideA / (insideA - insideB);
            result.add({a.x + t * (b.x - a.x), a.z + t * (b.z - a.z)});
        }
    }

    return result;
}

double areaInside(const Triangle& triangle, const Box& box)
{
    auto polygon = Polygon {};

    for (auto& corner: triangle.corners)
        polygon.add(corner);

    polygon = clipped(polygon, [&](Point p) { return p.x - box.west; });
    polygon = clipped(polygon, [&](Point p) { return box.east - p.x; });
    polygon = clipped(polygon, [&](Point p) { return p.z - box.north; });
    polygon = clipped(polygon, [&](Point p) { return box.south - p.z; });

    auto area = 0.0;

    for (auto index = 2; index < polygon.size(); ++index)
        area += windingArea(polygon[0], polygon[index - 1], polygon[index]);

    return area;
}

struct GroundOfTile
{
    World::TileKey key;
    eacp::Vector<Triangle> triangles;
};

struct Hit
{
    int numTriangles = 0;
    int surface = -1;
};

class SohoSurfaces
{
public:
    SohoSurfaces()
    {
        for (auto& tile: tiles)
            grounds.add({tile.key, trianglesOf(tile)});
    }

    Hit hitAt(Point point) const
    {
        auto size = (double) World::TileKey::sizeInMetres;
        auto key = World::TileKey {(int) std::floor(point.x / size),
                                   (int) std::floor(point.z / size)};
        auto hit = Hit {};

        for (auto& ground: grounds)
            if (ground.key == key)
                for (auto& triangle: ground.triangles)
                    if (contains(triangle, point))
                        hit = {hit.numTriangles + 1, triangle.surface};

        return hit;
    }

    eacp::Vector<World::Tile> tiles = Shapes::sohoGround(World::Soho::embedded());

private:
    static bool contains(const Triangle& triangle, Point point)
    {
        auto& [a, b, c] = triangle.corners;
        return windingArea(a, b, point) >= 0.0 && windingArea(b, c, point) >= 0.0
               && windingArea(c, a, point) >= 0.0;
    }

    eacp::Vector<GroundOfTile> grounds;
};

double distanceIntoRoad(double position,
                        const eacp::Vector<World::SohoStreet>& streets,
                        double pavementWidth)
{
    auto nearest = streets[0];

    for (auto& street: streets)
        if (std::abs(position - (double) street.centre)
            < std::abs(position - (double) nearest.centre))
            nearest = street;

    return (double) nearest.halfWidth - pavementWidth
           - std::abs(position - (double) nearest.centre);
}

auto tLayers = test("SohoGround/hasRoadAndPavementLayersOnTileKeys") = []
{
    auto soho = SohoSurfaces {};
    auto keys = std::set<World::TileKey> {};

    for (auto& tile: soho.tiles)
    {
        keys.insert(tile.key);
        check(tile.buildings.empty());
        check(!tile.ground.empty());

        for (auto& layer: tile.ground)
        {
            check(layer.surface == roadSurface || layer.surface == pavementSurface);
            check(layer.isSohoStone == (layer.surface == pavementSurface));

            for (auto& point: layer.points)
            {
                check(point.x >= 0.f && point.x <= 160.f);
                check(point.z >= 0.f && point.z <= 160.f);
            }
        }
    }

    check(soho.tiles.size() == 16);
    check((int) keys.size() == soho.tiles.size());
    check(*keys.begin() == World::TileKey {-2, -3});
    check(*keys.rbegin() == World::TileKey {1, 0});
};

auto tArea = test("SohoGround/coversTheRectangleOnceByArea") = []
{
    auto soho = SohoSurfaces {};
    auto roadArea = 0.0;
    auto pavementArea = 0.0;
    auto areaWithinDistrict = 0.0;

    for (auto& tile: soho.tiles)
    {
        for (auto& triangle: trianglesOf(tile))
        {
            auto& [a, b, c] = triangle.corners;
            auto area = windingArea(a, b, c);
            check(area > 0.0);

            (triangle.surface == roadSurface ? roadArea : pavementArea) += area;
            areaWithinDistrict += areaInside(triangle, district);
        }
    }

    constexpr auto expectedPavement = 272.8 * 420.4;
    check(std::abs(pavementArea - expectedPavement) < 0.1);
    check(std::abs(roadArea + pavementArea - district.area()) < 0.1);
    check(std::abs(areaWithinDistrict - district.area()) < 0.1);
};

auto tFormula = test("SohoGround/surfacesMatchTheOriginalsFormula") = []
{
    constexpr auto spacing = 2.37;
    constexpr auto rounding = 0.01;

    auto soho = SohoSurfaces {};
    auto table = World::Soho::embedded();
    auto numRoad = 0;
    auto numPavement = 0;
    auto numUncovered = 0;
    auto numWrong = 0;

    for (auto x = district.west + 0.05; x < district.east; x += spacing)
    {
        auto intoNorthSouth = distanceIntoRoad(x, table.northSouthStreets, 3.34);

        for (auto z = district.north + 0.05; z < district.south; z += spacing)
        {
            auto intoEastWest = distanceIntoRoad(z, table.eastWestStreets, 3.3);
            auto intoRoad = std::max(intoNorthSouth, intoEastWest);

            if (std::abs(intoRoad) < rounding)
                continue;

            auto isRoad = intoRoad > 0.0;
            auto hit = soho.hitAt({x, z});

            ++(isRoad ? numRoad : numPavement);
            numUncovered += hit.numTriangles == 0 ? 1 : 0;
            numWrong +=
                hit.surface != (isRoad ? roadSurface : pavementSurface) ? 1 : 0;
        }
    }

    check(numUncovered == 0);
    check(numWrong == 0);
    check(numRoad > 5000);
    check(numPavement > 15000);
};

auto tCobbles = test("SohoGround/cobblesLieBetweenTheCrossingsOfThreeStreets") = []
{
    auto cobbledArea = 0.0;
    auto areaOfThreeRoads = 0.0;

    for (auto& tile: SohoSurfaces {}.tiles)
        for (auto& layer: tile.ground)
        {
            if (!layer.isCobbled)
                continue;

            check(layer.surface == roadSurface);
            auto alone = World::Tile {};
            alone.key = tile.key;
            alone.ground.add(layer);

            for (auto& triangle: trianglesOf(alone))
            {
                cobbledArea += areaInside(triangle, district);

                for (auto centre: {-75.0, 0.0, 75.0})
                    areaOfThreeRoads += areaInside(
                        triangle, {centre - 4.36, centre + 4.36, -309.3, 129.3});
            }
        }

    constexpr auto lengthBetweenCrossings = 149.6 + 151.6 + 112.6;
    check(std::abs(cobbledArea - 3 * 8.72 * lengthBetweenCrossings) < 0.1);
    check(std::abs(cobbledArea - areaOfThreeRoads) < 0.01);
};

auto tKerbs = test("SohoGround/everyKerbFacesARoad") = []
{
    constexpr auto step = 0.05;
    auto soho = SohoSurfaces {};
    auto totalLength = 0.0;

    for (auto& tile: soho.tiles)
    {
        for (auto& kerb: kerbsOf(tile))
        {
            auto alongX = kerb.to.x - kerb.from.x;
            auto alongZ = kerb.to.z - kerb.from.z;
            auto length = std::hypot(alongX, alongZ);
            auto facingX = alongZ / length * step;
            auto facingZ = -alongX / length * step;
            auto middleX = (kerb.from.x + kerb.to.x) / 2.0;
            auto middleZ = (kerb.from.z + kerb.to.z) / 2.0;

            auto ahead = soho.hitAt({middleX + facingX, middleZ + facingZ});
            auto behind = soho.hitAt({middleX - facingX, middleZ - facingZ});

            check(kerb.surface == pavementSurface);
            check(ahead.surface == roadSurface);
            check(behind.surface == pavementSurface);
            totalLength += length;
        }
    }

    constexpr auto bothSidesOfEveryRoad = 10 * 420.4 + 8 * 272.8;
    check(std::abs(totalLength - bothSidesOfEveryRoad) < 0.1);
};

auto tNeighbours = test("SohoGround/meetsTheArchivesGroundWithoutOverlapOrGap") = []
{
    constexpr auto rim = 0.5;
    constexpr auto withRim = Box {district.west - rim,
                                  district.east + rim,
                                  district.north - rim,
                                  district.south + rim};

    auto archive = World::TileArchive::embedded();
    auto areaInDistrict = 0.0;
    auto baseLandInRim = 0.0;

    for (auto& tile: SohoSurfaces {}.tiles)
    {
        auto neighbour = archive.load(tile.key);

        for (auto& triangle: trianglesOf(neighbour))
        {
            auto inside = areaInside(triangle, district);
            areaInDistrict += inside;

            if (triangle.surface == baseLandSurface)
                baseLandInRim += areaInside(triangle, withRim) - inside;
        }
    }

    check(areaInDistrict < 0.01);
    check(std::abs(baseLandInRim - (withRim.area() - district.area())) < 0.1);
};

auto tTerrain = test("SohoGround/liesOnLevelTerrain") = []
{
    constexpr auto grade = 6.4f;
    auto terrain = World::Terrain::embedded();
    auto furthestOff = 0.f;

    for (auto x = -162.2f; x < 172.2f; x += 0.55f)
    {
        for (auto z = -324.f; z <= 144.f; z += 1.f)
        {
            auto off = std::abs(terrain.heightAt({x, z}) - grade);
            furthestOff = std::max(furthestOff, off);
        }
    }

    check(furthestOff < 0.001f);
};
} // namespace SohoGroundTests
