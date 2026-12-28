#include "Common.h"

#include <blendiny/Bridges/QueensboroTowers.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Shapes/BuildingPrisms.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <limits>

namespace QueensboroTowersTests
{
using namespace BridgeTestTools;
using eacp::LOG;

const Bridge& queensboro()
{
    return bridges()[1];
}

// The bridge with nothing but its towers.
const Bridge& bareTowers()
{
    static const auto bare = []
    {
        auto bridge = queensboro();
        bridge.pieces.clear();
        bridge.footprints.clear();
        bridge.cutIntoPieces();
        Bridges::addQueensboroTowers(bridge, manhattan());
        return bridge;
    }();
    return bare;
}

struct TowerPoint
{
    BridgePlace place;
    float height = 0.f;
};

template <typename Visit>
void forEachTowerPoint(const Visit& visit)
{
    constexpr auto numSteps = 24;
    auto& bridge = bareTowers();

    for (auto& piece: bridge.pieces)
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, piece.solids, bridge.frame);

        auto cornerAt = [&](int index)
        { return mesh.vertices[(int) mesh.indices[index]].position; };

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto a = cornerAt(first);
            auto b = cornerAt(first + 1);
            auto c = cornerAt(first + 2);

            for (auto i = 0; i <= numSteps; ++i)
                for (auto j = 0; i + j <= numSteps; ++j)
                {
                    auto point = a + (b - a) * ((float) i / (float) numSteps)
                                 + (c - a) * ((float) j / (float) numSteps);
                    visit(TowerPoint {placeOn(bridge, {point.x, point.z}), point.y});
                }
        }
    }
}

auto tTops = test("QueensboroTowers/reachTheirSurveyedHeights") = []
{
    constexpr auto surveyed = std::array {101.65f, 106.4f, 106.4f, 101.65f};
    auto towers = Bridges::queensboroTowers(queensboro().ends);

    for (auto index = std::size_t {}; index < towers.size(); ++index)
    {
        auto highest = 0.f;

        forEachTowerPoint(
            [&](const TowerPoint& point)
            {
                if (std::abs(point.place.station - towers[index].station) < 10.f)
                    highest = std::max(highest, point.height);
            });

        check(std::abs(highest - surveyed[index]) < 0.01f);
    }
};

auto tClear = test("QueensboroTowers/leaveTheRoadsAndPathsClear") = []
{
    constexpr auto halfRoadway = 9.175f;
    constexpr auto pathStart = 12.5f;
    constexpr auto pathEnd = 15.17f;
    constexpr auto headroom = 4.8f;
    constexpr auto pathHeadroom = 2.5f;

    auto& bridge = queensboro();
    auto numInTheWay = 0;
    auto lowestAboveUpperRoad = std::numeric_limits<float>::max();

    forEachTowerPoint(
        [&](const TowerPoint& point)
        {
            auto [station, offset] = point.place;
            auto across = std::abs(offset);
            auto aboveRoad = point.height - bridge.road.heightAt(station);
            auto aboveUpperRoad = point.height - bridge.upperRoadAt(station);
            auto isOverRoadway = across < halfRoadway && aboveRoad > 0.f;

            if (isOverRoadway)
                lowestAboveUpperRoad =
                    std::min(lowestAboveUpperRoad, aboveUpperRoad);

            numInTheWay += isOverRoadway && aboveUpperRoad < headroom;
            numInTheWay += across > pathStart && across < pathEnd && aboveRoad > 0.f
                           && aboveRoad < pathHeadroom;
        });

    LOG("The portals leave ", lowestAboveUpperRoad, " m above the upper road");
    check(numInTheWay == 0);
};

auto tPiers = test("QueensboroTowers/eachStandsOnTwoPiersInTheGround") = []
{
    auto& footprints = bareTowers().footprints;
    check(footprints.size() == 8);

    for (auto& tower: Bridges::queensboroTowers(queensboro().ends))
        check(std::ranges::count_if(footprints,
                                    [&](auto& footprint)
                                    { return footprint.station == tower.station; })
              == 2);

    auto lowest = std::numeric_limits<float>::max();
    forEachTowerPoint([&](const TowerPoint& point)
                      { lowest = std::min(lowest, point.height); });
    check(lowest < -3.f);

    auto numTriangles = 0;
    auto numBytes = std::size_t {};

    for (auto& piece: bareTowers().pieces)
    {
        auto mesh = Shapes::RoofDetailMesh {};
        Landmarks::addSolids(mesh, piece.solids, bareTowers().frame);
        numTriangles += mesh.indices.size() / 3;
        numBytes += (std::size_t) mesh.vertices.size() * sizeof(mesh.vertices[0])
                    + (std::size_t) mesh.indices.size() * sizeof(mesh.indices[0]);
    }

    LOG("The towers: ", numTriangles, " triangles, ", numBytes / 1000, " kB");
    check(numTriangles > 3000 && numTriangles < 7000);
};

auto tMarket = test("QueensboroTowers/theMarketStaysUnderTheRoad") = []
{
    constexpr auto market = 1045270;
    constexpr auto deckDepth = 1.39f;

    auto tiles = World::TileArchive::embedded().loadAll();
    auto numFound = 0;

    for (auto& tile: tiles)
    {
        Landmarks::correctSizes(tile.buildings);

        for (auto& building: tile.buildings)
        {
            if (building.bin != market)
                continue;

            ++numFound;
            auto roof = 0.f;

            for (auto& prism: Shapes::prismsOf(building, manhattan()))
                roof = std::max(roof, prism.top);

            for (auto corner: building.outline)
            {
                auto station = placeOn(queensboro(), corner).station;
                auto underside = queensboro().road.heightAt(station) - deckDepth;
                LOG("The market's roof is ", underside - roof, " m under the deck");
                check(roof > 20.f && underside - roof > 1.f);
            }
        }
    }

    check(numFound == 1);
};
} // namespace QueensboroTowersTests
