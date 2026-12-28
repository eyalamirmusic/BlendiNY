#include <blendiny/City/CityMeshes.h>
#include <blendiny/City/Ponds.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/GroundCover.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace PondsTests
{
using namespace nano;
using namespace blendiny;
using Movement::CollisionWorld;
using Movement::PlanVector;
using Render::Vec3;
using World::PointXZ;

constexpr auto waterBelowTerrain = 0.135f;

struct ParkPond
{
    bool contains(PointXZ point) const
    {
        return point.x > lowest.x && point.x < highest.x && point.z > lowest.z
               && point.z < highest.z;
    }

    bool touches(World::TileKey tile) const
    {
        constexpr auto size = (float) World::TileKey::sizeInMetres;
        auto corner = tile.origin();
        return corner.x < highest.x && corner.x + size > lowest.x
               && corner.z < highest.z && corner.z + size > lowest.z;
    }

    std::string_view name;
    PointXZ lowest;
    PointXZ highest;
    float terrainHeight;
    float squareMetres;

    // The terrain rises at some outlets and terraces, as in the original.
    float levelShare;
};

constexpr auto parkPonds = std::array {
    ParkPond {
        "The Pond", {-809.f, -5435.f}, {-605.f, -5210.f}, 9.62f, 14'000.f, 0.95f},
    ParkPond {"Conservatory Water",
              {-690.f, -6455.f},
              {-615.f, -6311.f},
              13.63f,
              6'000.f,
              0.95f},
    ParkPond {
        "Reservoir", {-1380.f, -8179.f}, {-689.f, -7338.f}, 35.11f, 380'000.f, 1.f},
    ParkPond {
        "The Pool", {-1504.f, -8649.f}, {-1344.f, -8528.f}, 15.32f, 5'000.f, 0.9f},
    ParkPond {
        "The Lake", {-1308.f, -6670.f}, {-823.f, -6117.f}, 17.07f, 70'000.f, 0.7f},
    ParkPond {"Turtle Pond",
              {-1116.f, -6885.f},
              {-937.f, -6798.f},
              30.35f,
              5'000.f,
              0.95f},
    ParkPond {"Harlem Meer",
              {-1117.f, -9266.f},
              {-761.f, -8983.f},
              4.03f,
              35'000.f,
              0.95f},
    ParkPond {"Morningside",
              {-1866.f, -9552.f},
              {-1818.f, -9473.f},
              9.15f,
              1'500.f,
              0.95f}};

struct PondTriangle
{
    PointXZ middle() const
    {
        auto sum = corners[0] + corners[1] + corners[2];
        return {sum.x / 3.f, sum.z / 3.f};
    }

    float squareMetres() const
    {
        return 0.5f
               * length(cross(corners[1] - corners[0], corners[2] - corners[0]));
    }

    bool isAt(float height) const
    {
        return std::ranges::all_of(corners,
                                   [&](const Vec3& corner)
                                   { return std::abs(corner.y - height) < 0.01f; });
    }

    std::array<Vec3, 3> corners;
};

struct DryTriangle
{
    bool contains(PointXZ point) const
    {
        auto side = [&](int index)
        {
            auto& from = corners[(std::size_t) index];
            auto& to = corners[(std::size_t) (index + 1) % 3];
            return (to.x - from.x) * (point.z - from.z)
                   - (to.z - from.z) * (point.x - from.x);
        };

        // Kerb faces have no area seen from above.
        return (side(0) > 0.f && side(1) > 0.f && side(2) > 0.f)
               || (side(0) < 0.f && side(1) < 0.f && side(2) < 0.f);
    }

    // Bare land and grass go on under every pond.
    bool isLowPath() const
    {
        return surface != (int) World::Surface::Land
               && surface != (int) World::Surface::Park
               && Shapes::groundLevelOf(surface) < -waterBelowTerrain;
    }

    std::array<PointXZ, 3> corners;
    int surface = 0;
};

struct ParkWaters
{
    ParkWaters()
    {
        for (auto& tile: tiles)
        {
            auto isInThePark = std::ranges::any_of(
                parkPonds,
                [&](const ParkPond& pond) { return pond.touches(tile.key); });

            if (isInThePark)
                add(City::separatePonds(
                    Shapes::groundMeshOf(tile, world.getTerrain())));
        }
    }

    void add(const City::GroundWithPonds& ground)
    {
        auto& [dry, ponds] = ground;

        for (auto first = 0; first < ponds.indices.size(); first += 3)
        {
            auto corner = [&, &water = ponds](int index)
            { return water.vertices[(int) water.indices[first + index]].position; };

            triangles.add({{corner(0), corner(1), corner(2)}});
        }

        for (auto first = 0; first < dry.indices.size(); first += 3)
        {
            auto vertex = [&, &land = dry](int index) -> const auto&
            { return land.vertices[(int) land.indices[first + index]]; };

            auto corner = [&](int index)
            { return PointXZ {vertex(index).x, vertex(index).z}; };

            dryTriangles.add({{corner(0), corner(1), corner(2)}, vertex(0).surface});
        }
    }

    eacp::Vector<PondTriangle> trianglesOf(const ParkPond& pond) const
    {
        auto found = eacp::Vector<PondTriangle> {};

        for (auto& triangle: triangles)
            if (pond.contains(triangle.middle()))
                found.add(triangle);

        return found;
    }

    bool isWater(PointXZ point) const
    {
        auto ground = world.getGround().levelAt(point);
        return ground && ground->surface == (int) World::Surface::Water;
    }

    eacp::Vector<World::Tile> tiles = World::TileArchive::embedded().loadAll();
    CollisionWorld world =
        CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    eacp::Vector<PondTriangle> triangles;
    eacp::Vector<DryTriangle> dryTriangles;
};

const ParkWaters& park()
{
    static const auto waters = ParkWaters {};
    return waters;
}

auto tSeparate = test("Ponds/areCutOutOfTheGround") = []
{
    auto water = World::GroundLayer {};
    water.surface = (int) World::Surface::Water;
    water.points = {{10.f, 10.f}, {10.f, 100.f}, {100.f, 100.f}, {100.f, 10.f}};
    water.triangleIndices = {0, 1, 2, 0, 2, 3};

    auto grass = water;
    grass.surface = (int) World::Surface::Park;

    for (auto& point: grass.points)
        point.x += 90.f;

    auto tile = City::CityTile {};
    tile.archived.ground.add(water);
    tile.archived.ground.add(grass);

    auto meshes = City::meshesOf(
        tile, World::Terrain::embedded(), City::BuildingColours::embedded());
    auto waterCover = (std::uint8_t) Render::GroundCover::Water;

    check(!meshes.ponds.indices.empty());
    check(meshes.ponds.bounds.minimum.x == 10.f);
    check(meshes.ponds.bounds.maximum.x == 100.f);
    check(!meshes.groundAndRoofs.indices.empty());
    check(meshes.groundAndRoofs.bounds.minimum.x == 100.f);
    check(std::ranges::none_of(meshes.groundAndRoofs.vertices,
                               [&](auto& vertex)
                               { return vertex.colour.values[3] == waterCover; }));
};

auto tTannin = test("Ponds/theReservoirIsClearAndTheLakeBrown") = []
{
    check(City::tanninOfWaterAt({-1000.f, -7700.f}) < 0.1f);
    check(City::tanninOfWaterAt({-1000.f, -6400.f}) > 0.9f);
    check(City::tanninOfWaterAt({-700.f, -5300.f}) == 0.69f);
};

auto tLevel = test("Ponds/areLevel") = []
{
    for (auto& pond: parkPonds)
    {
        auto total = 0.f;
        auto level = 0.f;
        auto height = pond.terrainHeight - waterBelowTerrain;

        for (auto& triangle: park().trianglesOf(pond))
        {
            auto area = triangle.squareMetres();
            total += area;
            level += triangle.isAt(height) ? area : 0.f;
        }

        check(total > pond.squareMetres);
        check(level >= pond.levelShare * total);
    }
};

auto tBanks = test("Ponds/areFlushWithTheirBanks") = []
{
    constexpr auto grassBelowWater = 0.045f;
    constexpr auto metresAshore = 0.5f;
    constexpr auto numWays = 8;
    auto& world = park().world;

    for (auto& pond: parkPonds)
    {
        auto numAshore = 0;
        auto numLower = 0;
        auto height = pond.terrainHeight - waterBelowTerrain;

        for (auto& triangle: park().trianglesOf(pond))
            for (auto& corner: triangle.corners)
                for (auto way = 0; way < numWays; ++way)
                {
                    auto angle = 2.f * std::numbers::pi_v<float>
                                 * (float) way / (float) numWays;
                    auto ashore =
                        PointXZ {corner.x + metresAshore * std::cos(angle),
                                 corner.z + metresAshore * std::sin(angle)};

                    if (std::abs(corner.y - height) > 0.01f
                        || park().isWater(ashore))
                        continue;

                    ++numAshore;
                    numLower +=
                        world.floorHeight(ashore) < corner.y - grassBelowWater;
                }

        check(numAshore > 100);
        check((float) numLower <= 0.02f * (float) numAshore);
    }
};

auto tPaths = test("Ponds/floodNoPath") = []
{
    for (auto& pond: parkPonds)
    {
        auto flooded = 0.f;

        for (auto& triangle: park().trianglesOf(pond))
            for (auto& dry: park().dryTriangles)
                if (dry.isLowPath() && dry.contains(triangle.middle())
                    && park().isWater(triangle.middle()))
                    flooded += triangle.squareMetres();

        check(flooded == 0.f);
    }
};

auto tWalking = test("Ponds/stopAWalker") = []
{
    constexpr auto step = CollisionWorld::longestStep;
    constexpr auto numWays = 32;
    auto& world = park().world;

    for (auto& pond: parkPonds)
    {
        auto numArrived = 0;
        auto numInTheWater = 0;
        auto middle = PlanVector {0.5 * (pond.lowest.x + pond.highest.x),
                                  0.5 * (pond.lowest.z + pond.highest.z)};
        auto reach =
            std::hypot(pond.highest.x - middle.x, pond.highest.z - middle.z) + 5.0;

        for (auto way = 0; way < numWays; ++way)
        {
            auto angle = 2.0 * std::numbers::pi * way / numWays;
            auto inwards = PlanVector {-std::cos(angle), -std::sin(angle)};
            auto distance = reach;

            auto placeAt = [&](double fromMiddle)
            {
                return PlanVector {middle.x - inwards.x * fromMiddle,
                                   middle.z - inwards.z * fromMiddle};
            };

            while (distance > 0.0 && !park().isWater(placeAt(distance).rounded()))
                distance -= step;

            auto walker = placeAt(distance + 1.0);
            auto start = walker.rounded();

            if (distance <= 0.0 || !world.canStand(start, world.floorHeight(start)))
                continue;

            ++numArrived;

            for (auto taken = 0; taken < 100; ++taken)
                walker = world.translate(walker,
                                         {inwards.x * step, inwards.z * step},
                                         world.floorHeight(walker.rounded()));

            numInTheWater += park().isWater(walker.rounded());
        }

        check(numArrived >= numWays / 2);
        check(numInTheWater == 0);
    }
};
} // namespace PondsTests
