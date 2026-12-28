#include <blendiny/Shapes/TunnelRoads.h>
#include <blendiny/World/Surface.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

namespace TunnelRoadsTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;
using World::RoadClass;

constexpr auto tileKey = World::TileKey {2, -3};
constexpr auto shoreX = 60.f;

PointXZ inWorld(float x, float z)
{
    return {tileKey.origin().x + x, tileKey.origin().z + z};
}

// Land up to shoreX, and beyond a slanted shore.
eacp::Vector<World::Ring> shoreline()
{
    return {{inWorld(-500.f, -500.f),
             inWorld(shoreX, -500.f),
             inWorld(shoreX, 500.f),
             inWorld(-500.f, 500.f)},
            {inWorld(120.f, -500.f),
             inWorld(500.f, -500.f),
             inWorld(500.f, 500.f),
             inWorld(150.f, 500.f)}};
}

World::StreetSegment streetAlong(float z, RoadClass roadClass)
{
    return {.start = inWorld(-20.f, z),
            .end = inWorld(100.f, z),
            .roadClass = roadClass};
}

// From one side of the tile to the other, 10 m wide, with kerbs along both sides.
World::GroundLayer roadAround(float z, World::Surface surface)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = {
        {0.f, z - 5.f}, {0.f, z + 5.f}, {160.f, z + 5.f}, {160.f, z - 5.f}};
    layer.triangleIndices = {0, 1, 2, 0, 2, 3};
    layer.skirtIndices = {2, 1, 0, 3};
    return layer;
}

World::Tile tileWith(std::initializer_list<World::StreetSegment> streets,
                     World::Surface surface = World::Surface::Asphalt)
{
    auto tile = World::Tile {};
    tile.key = tileKey;
    tile.streets = streets;
    tile.ground.add(roadAround(40.f, surface));
    return tile;
}

// Positive for triangles wound like those of roadAround().
double areaOf(const World::GroundLayer& layer)
{
    auto area = 0.0;

    for (auto first = 0; first < layer.triangleIndices.size(); first += 3)
    {
        auto cornerAt = [&](int corner)
        { return layer.points[(int) layer.triangleIndices[first + corner]]; };

        auto a = cornerAt(0);
        auto b = cornerAt(1);
        auto c = cornerAt(2);
        area +=
            ((double) b.z - a.z) * (c.x - a.x) - ((double) b.x - a.x) * (c.z - a.z);
    }

    return area / 2.0;
}

void removeTunnelRoads(World::Tile& tile)
{
    auto roads = Shapes::TunnelRoads {shoreline()};
    roads.add(tile);
    roads.removeFrom(tile);
}

bool isUntouched(World::Tile tile)
{
    auto before = tile.ground[0];
    removeTunnelRoads(tile);
    auto& after = tile.ground[0];

    return after.points == before.points
           && after.triangleIndices == before.triangleIndices
           && after.skirtIndices == before.skirtIndices;
}

auto tCut = test("TunnelRoads/theRoadEndsAtBothShores") = []
{
    auto tile = tileWith({streetAlong(38.f, RoadClass::Tunnel)});
    removeTunnelRoads(tile);

    // The far shore crosses z = 40 at x = 136.2.
    constexpr auto metresOfWater = 76.2;
    auto& layer = tile.ground[0];
    check(std::abs(areaOf(layer) - (160.0 - metresOfWater) * 10.0) < 0.5);

    for (auto index: layer.triangleIndices)
    {
        auto x = layer.points[(int) index].x;
        check(x <= shoreX || x > 136.f);
    }
};

auto tKerbs = test("TunnelRoads/kerbsEndWithTheirRoad") = []
{
    auto tile = tileWith({streetAlong(38.f, RoadClass::Tunnel)});
    removeTunnelRoads(tile);

    auto& layer = tile.ground[0];
    auto length = 0.f;

    for (auto first = 0; first < layer.skirtIndices.size(); first += 2)
    {
        auto from = layer.points[(int) layer.skirtIndices[first]];
        auto to = layer.points[(int) layer.skirtIndices[first + 1]];
        auto runsWest = from.z > 40.f;

        check(from.z == to.z);
        check((to.x < from.x) == runsWest);
        length += std::abs(to.x - from.x);
    }

    check(layer.skirtIndices.size() == 8);
    check(std::abs(length - 2.f * (160.f - 76.2f)) < 0.1f);
};

auto tKept = test("TunnelRoads/otherRoadsOverWaterStay") = []
{
    check(isUntouched(tileWith({})));
    check(isUntouched(tileWith({streetAlong(40.f, RoadClass::Street)})));
    check(isUntouched(tileWith({streetAlong(40.f, RoadClass::Bridge)})));
    check(isUntouched(tileWith({streetAlong(40.f, RoadClass::Bridge),
                                streetAlong(50.f, RoadClass::Tunnel)})));
    check(isUntouched(tileWith({streetAlong(80.f, RoadClass::Tunnel)})));
    check(isUntouched(
        tileWith({streetAlong(40.f, RoadClass::Tunnel)}, World::Surface::Flags)));
};

auto tNeighbour = test("TunnelRoads/aNeighbourCanListTheTunnel") = []
{
    auto tile = tileWith({});
    auto neighbour = World::Tile {};
    neighbour.streets = {streetAlong(38.f, RoadClass::Tunnel)};

    auto roads = Shapes::TunnelRoads {shoreline()};
    roads.add(tile);
    roads.add(neighbour);
    roads.removeFrom(tile);

    check(areaOf(tile.ground[0]) < 850.0);
};

auto tLand = test("TunnelRoads/roadsOnLandStay") = []
{
    auto tile = tileWith({streetAlong(40.f, RoadClass::Tunnel)});
    auto& layer = tile.ground[0];

    for (auto& point: layer.points)
        point.x = std::min(point.x, shoreX);

    check(isUntouched(tile));
};
} // namespace TunnelRoadsTests
