#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/RoadPaint.h>
#include <blendiny/Shapes/GroundMesh.h>
#include <blendiny/World/Angles.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace RoadPaintTests
{
using namespace nano;
using namespace blendiny;
using Render::Vec3;

constexpr auto redByte = 0;
constexpr auto greenByte = 1;

bool isGreenFill(const Render::RoadPaintPiece& piece)
{
    return piece.colourAndSymbol.values[redByte]
           < piece.colourAndSymbol.values[greenByte];
}

World::Tile tileWithLaneAt(float yaw)
{
    auto tile = World::Tile {};
    tile.roadMarkings.add({.type = World::MarkingType::GreenBikeLane,
                           .centre = {80.f, 80.f},
                           .yaw = yaw,
                           .length = 30.f,
                           .width = 1.62f});
    tile.roadMarkings.add({.type = World::MarkingType::GreenBikeLane,
                           .centre = {40.f, 80.f},
                           .yaw = yaw,
                           .length = 30.f,
                           .width = 1.62f});
    return tile;
}

World::Tile tileWithStopBarAt(float yaw)
{
    auto tile = World::Tile {};
    tile.roadMarkings.add({.type = World::MarkingType::StopBar,
                           .centre = {80.f, 80.f},
                           .yaw = yaw,
                           .length = 0.6f,
                           .width = 9.f});
    return tile;
}

Shapes::RoadMarkingMesh markingsOf(const World::Tile& tile)
{
    return Shapes::roadMarkingMeshOf(tile, World::Terrain::embedded());
}

// Seen from above, and positive when the front faces up.
double areaOf(const Vec3& a, const Vec3& b, const Vec3& c)
{
    return (((double) b.z - a.z) * ((double) c.x - a.x)
            - ((double) b.x - a.x) * ((double) c.z - a.z))
           / 2.0;
}

double areaOf(const Render::RoadPaintMesh& paint)
{
    auto area = 0.0;

    for (auto& piece: paint.pieces)
        for (auto corner: {1, 2})
            area += areaOf(piece.cornerAt(0),
                           piece.cornerAt(corner),
                           piece.cornerAt(corner + 1));

    return area;
}

double areaOf(const Shapes::RoadMarkingMesh& markings)
{
    auto cornerAt = [&](int index)
    {
        auto& vertex = markings.vertices[(int) markings.indices[index]];
        return Vec3 {vertex.x, vertex.y, vertex.z};
    };

    auto area = 0.0;

    for (auto first = 0; first < markings.indices.size(); first += 3)
        area += areaOf(cornerAt(first), cornerAt(first + 1), cornerAt(first + 2));

    return area;
}

float largestGapToTerrain(const Render::RoadPaintPiece& piece,
                          const World::Terrain& terrain)
{
    constexpr auto numSteps = 4;
    auto largest = 0.f;

    for (auto corner: {1, 2})
    {
        auto a = piece.cornerAt(0);
        auto towardsB = (piece.cornerAt(corner) - a) * (1.f / numSteps);
        auto towardsC = (piece.cornerAt(corner + 1) - a) * (1.f / numSteps);

        for (auto i = 0; i <= numSteps; ++i)
            for (auto j = 0; i + j <= numSteps; ++j)
            {
                auto point = a + towardsB * (float) i + towardsC * (float) j;
                auto road = terrain.heightAt({point.x, point.z})
                            + Shapes::groundLevelOf((int) World::Surface::Asphalt);
                largest = std::max(largest, std::abs(point.y - road));
            }
    }

    return largest;
}

auto tPaintKeepsAll = test("RoadPaint/everyCornerIsKeptInPlace") = []
{
    for (auto& tile: {tileWithLaneAt(0.7f), tileWithStopBarAt(0.7f)})
    {
        auto markings = markingsOf(tile);
        auto paint = City::roadPaintOf(markings);

        check(!paint.pieces.empty());
        check(std::abs(areaOf(paint) / areaOf(markings) - 1.0) < 1e-3);

        for (auto& piece: paint.pieces)
            for (auto corner = 0; corner < 4; ++corner)
            {
                auto position = piece.cornerAt(corner);

                auto isThere = [&](const Shapes::PaintVertex& vertex)
                {
                    constexpr auto tolerance = 0.005f;
                    auto offset = Vec3 {vertex.x, vertex.y, vertex.z} - position;
                    return length(offset) < tolerance;
                };

                check(std::ranges::any_of(markings.vertices, isThere));
                check(min(paint.bounds.minimum, position) == paint.bounds.minimum);
                check(max(paint.bounds.maximum, position) == paint.bounds.maximum);
            }
    }
};

auto tPaintOrder = test("RoadPaint/fillsComeBeforeTheLinesOfEveryLane") = []
{
    auto paint = City::roadPaintOf(markingsOf(tileWithLaneAt(0.f)));

    check(isGreenFill(paint.pieces.front()));
    check(!isGreenFill(paint.pieces.back()));
    check(std::ranges::is_partitioned(paint.pieces, isGreenFill));
};

auto tPaintDirection = test("RoadPaint/directionRunsAlongTheMarking") = []
{
    constexpr auto yaw = 0.7f;
    constexpr auto largestShort = 32767.f;
    auto axis = World::localZAxis(yaw);

    for (auto& piece: City::roadPaintOf(markingsOf(tileWithLaneAt(yaw))).pieces)
    {
        check(std::abs((float) piece.direction.values[0] / largestShort - axis.x)
              < 1e-4f);
        check(std::abs((float) piece.direction.values[1] / largestShort - axis.z)
              < 1e-4f);
    }
};

auto tPaintCity = test("RoadPaint/theCityIsPaintedCloseToItsRoads") = []
{
    constexpr auto largestAllowedGap = 0.005f;
    constexpr auto mostBytes = std::int64_t {20'000'000};

    auto city = City::CityMeshes::embedded();
    auto terrain = World::Terrain::embedded();
    auto numPieces = std::int64_t {};
    auto numPaintedTiles = 0;
    auto largestGap = 0.f;

    for (auto& tile: city.tiles)
    {
        numPieces += tile.roadPaint.pieces.size();
        numPaintedTiles += !tile.roadPaint.pieces.empty();

        for (auto& piece: tile.roadPaint.pieces)
            largestGap = std::max(largestGap, largestGapToTerrain(piece, terrain));
    }

    auto numBytes = numPieces * (std::int64_t) sizeof(Render::RoadPaintPiece);
    eacp::LOG("road paint: " + std::to_string(numBytes) + " bytes");

    check(numPaintedTiles > 1500);
    check(numPieces > 250000);
    check(numBytes < mostBytes);
    check(largestGap < largestAllowedGap);
};
} // namespace RoadPaintTests
