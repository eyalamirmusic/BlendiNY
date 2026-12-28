#include "Common.h"

#include <blendiny/Bridges/Brooklyn.h>
#include <blendiny/Landmarks/SolidShapes.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <limits>

namespace BrooklynTowersTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Shapes::RoofDetailMesh;

constexpr auto towers =
    std::array {Bridges::brooklynEnds.nearTower, Bridges::brooklynEnds.farTower};

constexpr auto towerRoad = 37.68f;
constexpr auto archTip = 73.34f;
constexpr auto archOffset = 7.85f;

// The bridge with nothing but its towers.
const Bridge& bareTowers()
{
    static const auto bare = []
    {
        auto bridge =
            *std::ranges::find(bridges(), "Brooklyn Bridge", &Bridge::name);
        bridge.pieces.clear();
        bridge.footprints.clear();
        bridge.cutIntoPieces();
        Bridges::addBrooklynTowers(bridge);
        return bridge;
    }();
    return bare;
}

const RoofDetailMesh& towerMesh()
{
    static const auto whole = []
    {
        auto mesh = RoofDetailMesh {};

        for (auto& piece: bareTowers().pieces)
            Landmarks::addSolids(mesh, piece.solids, bareTowers().frame);

        return mesh;
    }();
    return whole;
}

template <typename Visit>
void forEachTriangle(const Visit& visit)
{
    auto& mesh = towerMesh();
    auto cornerAt = [&](int index)
    { return mesh.vertices[(int) mesh.indices[index]].position; };

    for (auto first = 0; first < mesh.indices.size(); first += 3)
        visit(cornerAt(first), cornerAt(first + 1), cornerAt(first + 2));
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

    forEachTriangle(
        [&](const Vec3& a, const Vec3& b, const Vec3& c)
        {
            for (auto i = 0; i <= numSteps; ++i)
                for (auto j = 0; i + j <= numSteps; ++j)
                {
                    auto point = a + (b - a) * ((float) i / (float) numSteps)
                                 + (c - a) * ((float) j / (float) numSteps);
                    visit(TowerPoint {placeOn(bareTowers(), {point.x, point.z}),
                                      point.y});
                }
        });
}

// The lowest stone above the road there.
float headAt(float offset, float station)
{
    auto [x, z] = bareTowers().worldAt(offset, station);
    auto head = std::numeric_limits<float>::max();

    auto areaOf = [](const Vec3& a, const Vec3& b, const Vec3& c)
    { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };

    forEachTriangle(
        [&](const Vec3& a, const Vec3& b, const Vec3& c)
        {
            auto point = Vec3 {x, 0.f, z};
            auto area = areaOf(a, b, c);

            if (std::abs(area) < 0.001f)
                return;

            auto shareA = areaOf(point, b, c) / area;
            auto shareB = areaOf(a, point, c) / area;
            auto shareC = 1.f - shareA - shareB;
            auto height = a.y * shareA + b.y * shareB + c.y * shareC;

            if (std::min({shareA, shareB, shareC}) >= 0.f && height > towerRoad)
                head = std::min(head, height);
        });

    return head;
}

auto tTops = test("BrooklynTowers/reachTheirSurveyedHeights") = []
{
    constexpr auto besideTheSaddles = 15.f;

    for (auto tower: towers)
    {
        auto stone = 0.f;
        auto pole = 0.f;

        forEachTowerPoint(
            [&](const TowerPoint& point)
            {
                auto [station, offset] = point.place;

                if (std::abs(station - tower) > 20.f)
                    return;

                pole = std::max(pole, point.height);

                if (std::abs(offset) > besideTheSaddles)
                    stone = std::max(stone, point.height);
            });

        LOG("A tower's stone reaches ", stone, " m, and its flagpole ", pole);
        check(std::abs(stone - 83.93f) < 0.01f);
        check(std::abs(pole - 92.88f) < 0.01f);
    }
};

auto tArches = test("BrooklynTowers/haveTwoPointedArches") = []
{
    // From the document: each half has a radius of 16.23 m, and is 5.15 m wide.
    constexpr auto radius = 16.2314f;
    constexpr auto halfWidth = 5.15f;
    constexpr auto springing = 61.48f;

    for (auto tower: towers)
        for (auto side: {-1.f, 1.f})
            for (auto along: {-4.7f, -4.4f, 0.03f, 4.4f, 4.7f})
            {
                auto headBeside = [&](float aside)
                { return headAt(side * archOffset + aside, tower + along); };

                check(std::abs(headBeside(0.f) - archTip) < 0.02f);

                for (auto aside: {-4.5f, -2.5f, -0.5f, 0.5f, 2.5f, 4.5f})
                {
                    auto across = std::abs(aside) + radius - halfWidth;
                    auto expected =
                        springing + std::sqrt(radius * radius - across * across);
                    check(std::abs(headBeside(aside) - expected) < 0.03f);
                }

                check(headBeside(0.f) - headBeside(0.5f) > 0.4f);
                check(headBeside(0.f) - headBeside(-0.5f) > 0.4f);
            }
};

auto tClear = test("BrooklynTowers/leaveTheRoadsAndThePromenadeClear") = []
{
    constexpr auto besideTheCentreShaft = 2.9f;
    constexpr auto insideTheOuterKerb = 12.16f;
    constexpr auto archesStart = 61.f;

    auto& bridge = bareTowers();
    auto numInTheWay = 0;
    auto nearestBeside = std::numeric_limits<float>::max();

    forEachTowerPoint(
        [&](const TowerPoint& point)
        {
            auto [station, offset] = point.place;
            auto across = std::abs(offset);
            auto isBetweenTheShafts =
                across > besideTheCentreShaft && across < insideTheOuterKerb;

            numInTheWay += isBetweenTheShafts && point.height < archesStart
                           && point.height > bridge.road.heightAt(station);

            if (point.height > towerRoad + 0.1f && point.height < archesStart
                && across > archOffset)
                nearestBeside = std::min(nearestBeside, across);
        });

    LOG("The outer shafts start ", nearestBeside, " m from the middle");
    check(numInTheWay == 0);

    for (auto tower: towers)
        for (auto along = -8.f; along <= 8.f; along += 1.f)
        {
            auto halfWidth = Bridges::brooklynPromenadeHalfWidthAt(tower + along);
            auto passage = halfWidth - besideTheCentreShaft;
            check(passage > 3.5f && halfWidth < insideTheOuterKerb);
        }
};

auto tBases = test("BrooklynTowers/standInTheRiverbed") = []
{
    auto lowest = std::numeric_limits<float>::max();
    forEachTowerPoint([&](const TowerPoint& point)
                      { lowest = std::min(lowest, point.height); });
    check(lowest < -3.f);
    check(bareTowers().footprints.size() == 2);

    auto& mesh = towerMesh();
    auto numTriangles = mesh.indices.size() / 3;
    auto numBytes = (std::size_t) mesh.vertices.size() * sizeof(mesh.vertices[0])
                    + (std::size_t) mesh.indices.size() * sizeof(mesh.indices[0]);

    LOG("The towers: ", numTriangles, " triangles, ", numBytes / 1000, " kB");
    check(numTriangles > 3000 && numTriangles < 8000);
};
} // namespace BrooklynTowersTests
