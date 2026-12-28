#include <blendiny/City/FarLandMeshes.h>
#include <blendiny/World/CityPlan.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

namespace FarLandMeshesTests
{
using namespace nano;
using namespace blendiny;
using Render::Mesh;
using Render::Vec3;
using World::FarPointKind;
using World::PointXZ;
using World::Ring;

const World::FarLand& cityFarLand()
{
    static const auto far = World::FarLand::embedded();
    return far;
}

const World::Terrain& manhattan()
{
    static const auto terrain = World::Terrain::embedded();
    return terrain;
}

struct Corners
{
    Corners(const Mesh& mesh, int first)
        : a(mesh.vertices[(int) mesh.indices[first]].position)
        , b(mesh.vertices[(int) mesh.indices[first + 1]].position)
        , c(mesh.vertices[(int) mesh.indices[first + 2]].position)
    {
    }

    Vec3 doubledArea() const { return cross(b - a, c - a); }

    Vec3 a;
    Vec3 b;
    Vec3 c;
};

bool isSound(const Mesh& mesh)
{
    if (mesh.indices.empty() || mesh.indices.size() % 3 != 0)
        return false;

    for (auto index: mesh.indices)
        if ((int) index >= mesh.vertices.size())
            return false;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto packed = mesh.vertices[(int) mesh.indices[first]].normal;
        auto facing = Corners {mesh, first}.doubledArea();

        if (dot(facing, Render::unpackedNormal(packed)) < 0.f)
            return false;
    }

    return true;
}

// A square of land with a quay wall along its south side, and a second square to
// its north that shares an edge walled on both.
World::FarLand twoSquares(bool wallsReversed)
{
    auto far = World::FarLand {};
    auto addPoint = [&](float x, float z)
    {
        far.points.add({{x, z}, 1.f, FarPointKind::ShoreTop});
        far.points.add({{x, z}, -2.f, FarPointKind::ShoreBottom});
    };

    for (auto z: {0.f, -10.f, -20.f})
    {
        addPoint(0.f, z);
        addPoint(10.f, z);
    }

    auto addTriangle = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        for (auto index: {a, b, c})
            far.triangleIndices.add(index);
    };

    auto addWall = [&](std::uint32_t from, std::uint32_t to)
    {
        if (wallsReversed)
            std::swap(from, to);

        addTriangle(from, from + 1, to + 1);
        addTriangle(to + 1, to, from);
    };

    addTriangle(0, 2, 6);
    addTriangle(0, 4, 6);
    addTriangle(4, 6, 10);
    addTriangle(4, 8, 10);
    addWall(0, 2);
    addWall(4, 6);

    return far;
}

auto tGround = test("FarLandMeshes/quayWallsFaceTheWater") = []
{
    for (auto wallsReversed: {false, true})
    {
        auto mesh = City::farGroundOf(twoSquares(wallsReversed));
        constexpr auto numTops = 4;
        constexpr auto numWallTriangles = 2;

        check(isSound(mesh));
        check(mesh.indices.size() == 3 * (numTops + numWallTriangles));

        for (auto first = 0; first < 3 * numTops; first += 3)
            check(Corners {mesh, first}.doubledArea().y > 0.f);

        for (auto first = 3 * numTops; first < mesh.indices.size(); first += 3)
            check(Corners {mesh, first}.doubledArea().z > 0.f);
    }
};

auto tBuildings = test("FarLandMeshes/buildingsAreSplitIntoSquares") = []
{
    auto far = World::FarLand {};
    auto building = World::FarBuilding {};
    building.height = 30.f;
    building.width = 20.f;
    building.depth = 10.f;

    for (auto x: {2000.f, 2100.f, 9000.f})
    {
        building.position = {x, 100.f};
        far.buildings.add(building);
    }

    auto block = World::WaterfrontBlock {};
    block.outline = {{9100.f, 100.f}, {9110.f, 100.f}, {9110.f, 120.f}};
    block.top = 45.f;
    far.waterfront.add(block);

    auto meshes = City::farBuildingsOf(far, manhattan());
    check(meshes.size() == 2);

    constexpr auto trianglesPerBox = 4 * 2 + 2;
    constexpr auto trianglesPerWedge = 3 * 2 + 1;
    check(meshes[0].indices.size() == 3 * 2 * trianglesPerBox);
    check(meshes[1].indices.size() == 3 * (trianglesPerBox + trianglesPerWedge));
    check(meshes[1].bounds.maximum.y == 45.f);

    for (auto& mesh: meshes)
        check(isSound(mesh));
};

auto tEmbedded = test("FarLandMeshes/theEmbeddedLandIsSound") = []
{
    auto ground = City::farGroundOf(cityFarLand());
    check(isSound(ground));
    check(ground.bounds.maximum.y == 114.f);
    check(ground.bounds.minimum.y == -2.f);

    auto meshes = City::farBuildingsOf(cityFarLand(), manhattan());
    check(std::ranges::all_of(meshes, isSound));
};

template <typename Distance>
Ring clipped(const Ring& polygon, const Distance& distanceInside)
{
    auto result = Ring {};

    for (auto index = 0; index < polygon.size(); ++index)
    {
        auto from = polygon[index];
        auto to = polygon[(index + 1) % polygon.size()];
        auto fromInside = distanceInside(from);
        auto toInside = distanceInside(to);

        if (fromInside >= 0.0)
            result.add(from);

        if ((fromInside >= 0.0) != (toInside >= 0.0))
        {
            auto share = (float) (fromInside / (fromInside - toInside));
            result.add({from.x + (to.x - from.x) * share,
                        from.z + (to.z - from.z) * share});
        }
    }

    return result;
}

double areaOf(const Ring& ring)
{
    auto doubled = 0.0;

    for (auto index = 1; index + 1 < ring.size(); ++index)
        doubled += ((double) ring[index].x - ring[0].x)
                       * ((double) ring[index + 1].z - ring[0].z)
                   - ((double) ring[index + 1].x - ring[0].x)
                         * ((double) ring[index].z - ring[0].z);

    return std::abs(doubled) * 0.5;
}

// Adds up the parts of the triangle north of each of the outline's edges, which
// cancel outside it.
double sharedArea(const Ring& triangle, const Ring& outline)
{
    auto area = 0.0;

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];
        auto west = std::min(from.x, to.x);
        auto east = std::max(from.x, to.x);

        auto isWest = [&](PointXZ point) { return point.x <= west; };
        auto isEast = [&](PointXZ point) { return point.x >= east; };

        if (west == east || std::ranges::all_of(triangle, isWest)
            || std::ranges::all_of(triangle, isEast))
            continue;

        auto slope = ((double) to.z - from.z) / ((double) to.x - from.x);
        auto part =
            clipped(triangle, [&](PointXZ p) { return (double) p.x - west; });
        part = clipped(part, [&](PointXZ p) { return (double) east - p.x; });
        part = clipped(
            part, [&](PointXZ p) { return from.z + slope * (p.x - from.x) - p.z; });

        area += to.x > from.x ? areaOf(part) : -areaOf(part);
    }

    return std::abs(area);
}

bool contains(const Ring& outline, PointXZ point)
{
    auto inside = false;

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];

        if ((from.z > point.z) != (to.z > point.z)
            && point.x
                   < from.x + (to.x - from.x) * (point.z - from.z) / (to.z - from.z))
            inside = !inside;
    }

    return inside;
}

auto tOverlap = test("FarLandMeshes/theLandMeetsManhattansCoastWithoutOverlap") = []
{
    // Slivers along shared borders, at Marble Hill and Brooklyn's piers, where
    // both coasts are rounded to a metre.
    constexpr auto mostSquareMetresOfSlivers = 1200.0;

    auto shoreline = World::CityPlan::embedded().shoreline;
    auto ground = City::farGroundOf(cityFarLand());
    auto overlap = 0.0;

    for (auto& outline: shoreline)
    {
        auto bounds = Render::Bounds {};

        for (auto [x, z]: outline)
            bounds.include(Vec3 {x, 0.f, z});

        for (auto first = 0; first < ground.indices.size(); first += 3)
        {
            auto [a, b, c] = Corners {ground, first};
            auto isApart = std::max({a.x, b.x, c.x}) <= bounds.minimum.x
                           || std::min({a.x, b.x, c.x}) >= bounds.maximum.x
                           || std::max({a.z, b.z, c.z}) <= bounds.minimum.z
                           || std::min({a.z, b.z, c.z}) >= bounds.maximum.z;

            // The relief lies over the flat land, so count only that.
            auto isFlatLand = a.y == 1.f && b.y == 1.f && c.y == 1.f;

            if (!isApart && isFlatLand)
                overlap += sharedArea({{a.x, a.z}, {b.x, b.z}, {c.x, c.z}}, outline);
        }
    }

    check(overlap < mostSquareMetresOfSlivers);

    auto isOnManhattan = [&](PointXZ point)
    {
        return std::ranges::any_of(shoreline,
                                   [&](const Ring& outline)
                                   { return contains(outline, point); });
    };

    for (auto& point: cityFarLand().points)
        if (point.kind == FarPointKind::Relief)
            check(!isOnManhattan(point.position));

    for (auto& building: cityFarLand().buildings)
        check(!isOnManhattan(building.position));

    for (auto& block: cityFarLand().waterfront)
        check(std::ranges::none_of(block.outline, isOnManhattan));
};
} // namespace FarLandMeshesTests
