#include "Common.h"

#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/World/FarLand.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <utility>

namespace BridgesTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Shapes::RoofDetailMesh;

constexpr auto asphalt = Shapes::SrgbColour {0x53, 0x53, 0x54};
constexpr auto brooklynAsphalt = Shapes::SrgbColour {0x60, 0x5f, 0x5e};
constexpr auto oneCentimetre = 0.01f;

// From Blendi's districts/bridges.js and brooklyn.js, but for the first two far ends.
struct SurveyedRoad
{
    std::array<float, 7> stations;
    std::array<float, 7> heights;
    float upperDeckRise = 0.f;
};

const std::array<SurveyedRoad, 4>& surveyedRoads()
{
    static const auto roads = std::array<SurveyedRoad, 4> {
        SurveyedRoad {{-963.f, -149.61f, 32.2f, 276.04f, 519.88f, 701.69f, 1265.f},
                      {8.77f, 34.1f, 40.9f, 44.3f, 40.9f, 34.1f, 14.1f}},
        SurveyedRoad {{-779.f, -526.5f, -383.4f, 42.71f, 468.82f, 608.72f, 1115.f},
                      {19.1f, 38.f, 42.f, 43.9f, 42.f, 38.f, 5.4f},
                      6.2f},
        SurveyedRoad {{-451.f, -308.93f, -123.f, 410.4f, 943.8f, 1141.92f, 1290.f},
                      {51.8f, 61.4f, 62.9f, 67.2f, 62.9f, 61.4f, 54.f},
                      8.3f},
        SurveyedRoad {{42.f, 514.94f, 798.4f, 1041.55f, 1284.71f, 1568.17f, 1833.f},
                      {12.55f, 27.55f, 37.68f, 42.2f, 37.68f, 27.55f, 15.38f}}};
    return roads;
}

RoofDetailMesh meshOf(const Bridge& bridge,
                      const eacp::Vector<Bridges::Solid>& solids)
{
    auto mesh = RoofDetailMesh {};
    Landmarks::addSolids(mesh, solids, bridge.frame);
    return mesh;
}

// The heights of the asphalt drawn at a station, from the lowest up.
eacp::Vector<float> drawnRoadsAt(const Bridge& bridge, float station)
{
    auto heights = eacp::Vector<float> {};

    for (auto& piece: bridge.pieces)
        for (auto& vertex: meshOf(bridge, piece.solids).vertices)
        {
            auto [x, height, z] = vertex.position;

            if ((vertex.colour == asphalt || vertex.colour == brooklynAsphalt)
                && std::abs(placeOn(bridge, {x, z}).station - station) < 0.02f)
                heights.add(height);
        }

    std::ranges::sort(heights);
    return heights;
}

auto tHeights = test("Bridges/theRoadsAreAsHighAsSurveyed") = []
{
    check(bridges().size() == 4);

    for (auto index = 0; index < bridges().size(); ++index)
    {
        auto& bridge = bridges()[index];
        auto& surveyed = surveyedRoads()[(std::size_t) index];

        for (auto point = std::size_t {}; point < surveyed.stations.size(); ++point)
        {
            auto station = surveyed.stations[point];
            auto height = surveyed.heights[point];
            auto isAtEnd = point == 0 || point + 1 == surveyed.stations.size();
            auto rise = isAtEnd ? 0.f : surveyed.upperDeckRise;
            auto drawn = drawnRoadsAt(bridge, station);

            check(std::abs(bridge.road.heightAt(station) - height) < oneCentimetre);
            check(std::abs(bridge.upperRoadAt(station) - height - rise)
                  < oneCentimetre);
            check(!drawn.empty());

            if (drawn.empty())
                continue;

            check(std::abs(drawn.front() - height) < oneCentimetre);
            check(std::abs(drawn.back() - height - rise) < oneCentimetre);
        }
    }
};

auto tBetween = test("Bridges/theDrawnRoadFollowsItsLineBetweenStations") = []
{
    for (auto& bridge: bridges())
    {
        auto stations = bridge.deckStations();

        for (auto index = 1; index < stations.size(); ++index)
        {
            auto from = stations[index - 1];
            auto to = stations[index];
            auto drawn =
                (bridge.road.heightAt(from) + bridge.road.heightAt(to)) * 0.5f;

            check(to - from > 0.1f && to - from < 27.01f);
            check(std::abs(bridge.road.heightAt((from + to) * 0.5f) - drawn)
                  < oneCentimetre);
        }
    }
};

auto tPieces = test("Bridges/piecesFollowEachOtherAndEndAtTheTowers") = []
{
    for (auto& bridge: bridges())
    {
        auto& pieces = bridge.pieces;
        auto endsAt = [&](float station)
        {
            return std::ranges::any_of(
                pieces, [&](auto& piece) { return piece.end == station; });
        };

        check(pieces.size() >= 6 && pieces.size() <= 8);
        check(pieces.front().start == bridge.road.start());
        check(pieces.back().end == bridge.road.end());
        check(endsAt(bridge.ends.nearTower) && endsAt(bridge.ends.farTower));

        for (auto index = 0; index < pieces.size(); ++index)
        {
            check(pieces[index].end - pieces[index].start < 400.f);
            check(!pieces[index].solids.empty());

            if (index > 0)
                check(pieces[index].start == pieces[index - 1].end);
        }
    }
};

bool isClosedAndFacesOutwards(const RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};
    auto middle = mesh.vertices[0].position;
    auto volume = 0.0;

    auto cornerAt = [&](int index)
    { return mesh.vertices[(int) mesh.indices[index]].position; };

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corners =
            std::array {cornerAt(first), cornerAt(first + 1), cornerAt(first + 2)};
        volume += dot(corners[0] - middle,
                      cross(corners[1] - middle, corners[2] - middle));

        for (auto side = std::size_t {}; side < 3; ++side)
        {
            auto [fromX, fromY, fromZ] = corners[side];
            auto [toX, toY, toZ] = corners[(side + 1) % 3];
            auto from = Position {fromX, fromY, fromZ};
            auto to = Position {toX, toY, toZ};
            ++edges[{from, to}];
            --edges[{to, from}];
        }
    }

    return volume > 0.0
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

auto tClosed = test("Bridges/everySolidIsClosedAndFacesOutwards") = []
{
    auto numWrong = 0;

    for (auto& bridge: bridges())
        for (auto& piece: bridge.pieces)
            for (auto& solid: piece.solids)
                numWrong += !isClosedAndFacesOutwards(meshOf(bridge, {solid}));

    check(numWrong == 0);
};

// Of the ground across the rivers, or nothing over water.
std::optional<float> farGroundAt(const World::FarLand& far, World::PointXZ at)
{
    auto highest = std::optional<float> {};

    for (auto first = 0; first < far.triangleIndices.size(); first += 3)
    {
        auto corner = [&](int index) -> const World::FarPoint&
        { return far.points[(int) far.triangleIndices[first + index]]; };

        auto areaOf = [](World::PointXZ a, World::PointXZ b, World::PointXZ c)
        { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };

        auto a = corner(0).position;
        auto b = corner(1).position;
        auto c = corner(2).position;
        auto area = areaOf(a, b, c);

        if (std::abs(area) < 0.01f)
            continue;

        auto shareA = areaOf(at, b, c) / area;
        auto shareB = areaOf(a, at, c) / area;
        auto shareC = 1.f - shareA - shareB;

        if (std::min({shareA, shareB, shareC}) < 0.f)
            continue;

        auto height = corner(0).height * shareA + corner(1).height * shareB
                      + corner(2).height * shareC;
        highest = std::max(highest.value_or(height), height);
    }

    return highest;
}

auto tFarEnds = test("Bridges/theFarEndsReachTheGround") = []
{
    auto far = World::FarLand::embedded();

    for (auto index: {0, 1})
    {
        auto& bridge = bridges()[index];
        auto lowestGap = 1000.f;

        for (auto station: bridge.deckStations())
        {
            auto ground = farGroundAt(far, bridge.worldAt(0.f, station));

            if (station > bridge.ends.farAnchorage && ground)
                lowestGap =
                    std::min(lowestGap, bridge.road.heightAt(station) - *ground);
        }

        auto end = bridge.road.end();
        auto ground = farGroundAt(far, bridge.worldAt(0.f, end));
        check(ground.has_value());

        if (!ground)
            continue;

        LOG(bridge.name,
            " ends ",
            bridge.road.heightAt(end) - *ground,
            " m above the ground, and is nowhere closer than ",
            lowestGap);
        check(lowestGap > 0.f);
        check(bridge.road.heightAt(end) - *ground < 0.3f);
    }
};

auto tMeshes = test("Bridges/eachPieceIsAMeshOfItsOwn") = []
{
    for (auto& bridge: bridges())
    {
        auto meshes = City::bridgeMeshesOf(bridge);
        auto numTriangles = 0;
        auto numBytes = std::size_t {};
        check(meshes.size() == bridge.pieces.size());

        for (auto& mesh: meshes)
        {
            auto size = mesh.bounds.maximum - mesh.bounds.minimum;
            check(std::hypot(size.x, size.z) < 460.f);
            numTriangles += mesh.indices.size() / 3;
            numBytes +=
                (std::size_t) mesh.vertices.size() * sizeof(mesh.vertices[0])
                + (std::size_t) mesh.indices.size() * sizeof(mesh.indices[0]);
        }

        LOG(bridge.name,
            ": ",
            meshes.size(),
            " pieces, ",
            numTriangles,
            " triangles, ",
            numBytes / 1000,
            " kB");
        check(numTriangles > 5000 && numTriangles < 60000);
    }
};
} // namespace BridgesTests
