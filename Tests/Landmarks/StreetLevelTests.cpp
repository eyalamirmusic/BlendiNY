#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace StreetLevelTests
{
using namespace nano;
using namespace blendiny;
using World::PointXZ;

constexpr auto parkAvenue432 = 1088817;
constexpr auto lexingtonAvenue601 = 1036474;

constexpr auto uptown = 0.0;
constexpr auto east = std::numbers::pi * 0.5;

// The tiles below a landmark, as the app walks on them and as it draws them.
struct Plot
{
    Plot(int bin, const eacp::Vector<World::TileKey>& keys)
        : landmark(*Landmarks::findLandmark(bin))
        , tiles(loaded(keys))
        , world(worldOf(tiles))
    {
    }

    static eacp::Vector<World::Tile> loaded(const eacp::Vector<World::TileKey>& keys)
    {
        auto archive = World::TileArchive::embedded();
        auto result = eacp::Vector<World::Tile> {};

        for (auto key: keys)
            result.add(archive.load(key));

        return result;
    }

    static Movement::CollisionWorld worldOf(eacp::Vector<World::Tile> tiles)
    {
        for (auto& tile: tiles)
        {
            Landmarks::openStreetLevel(tile.buildings);
            Landmarks::addPaving(tile);
        }

        return {Movement::GroundLevels {tiles},
                Movement::Footprints {tiles},
                World::Terrain::embedded()};
    }

    eacp::Vector<Render::Mesh> drawn() const
    {
        auto colours = City::BuildingColours::embedded();
        auto meshes = eacp::Vector<Render::Mesh> {};

        for (auto& tile: tiles)
            meshes.add(City::meshesOf({tile, {}, {}}, world.getTerrain(), colours)
                           .groundAndRoofs);

        return meshes;
    }

    Movement::Walker walkerAt(PointXZ local) const
    {
        auto [x, z] = landmark.frame.toWorld(local);
        return {world, {x, z}};
    }

    PointXZ localOf(const Movement::Walker& walker) const
    {
        auto position = walker.getPosition();
        auto x = (float) position.x - landmark.frame.centre.x;
        auto z = (float) position.z - landmark.frame.centre.z;
        auto cosine = std::cos(landmark.frame.turn);
        auto sine = std::sin(landmark.frame.turn);

        return {x * cosine - z * sine, x * sine + z * cosine};
    }

    // Along the landmark's own axes, calling visit after every frame.
    template <typename Visit>
    void walk(Movement::Walker& walker,
              double yaw,
              double metres,
              const Visit& visit) const
    {
        constexpr auto frame = 1.0 / 60.0;
        auto numFrames =
            (int) std::ceil(metres / (Movement::Walker::walkSpeed * frame));

        for (auto index = 0; index < numFrames; ++index)
        {
            walker.update(
                world, {.forward = 1.0, .yaw = yaw - landmark.frame.turn}, frame);
            visit(walker);
        }
    }

    const Landmarks::Landmark& landmark;
    eacp::Vector<World::Tile> tiles;
    Movement::CollisionWorld world;
};

// Of the highest triangle over the point.
float drawnHeightAt(const eacp::Vector<Render::Mesh>& meshes, PointXZ point)
{
    auto highest = std::numeric_limits<float>::lowest();

    for (auto& mesh: meshes)
        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto corner = [&](int index)
            { return mesh.vertices[(int) mesh.indices[first + index]].position; };

            auto a = corner(0);
            auto b = corner(1);
            auto c = corner(2);

            auto side = [&](const auto& from, const auto& to)
            {
                return (to.x - from.x) * (point.z - from.z)
                       - (to.z - from.z) * (point.x - from.x);
            };

            auto ofA = side(b, c);
            auto ofB = side(c, a);
            auto ofC = side(a, b);
            auto [least, most] = std::minmax({ofA, ofB, ofC});
            auto total = ofA + ofB + ofC;

            if ((least < 0.f && most > 0.f) || std::abs(total) < 1e-6f)
                continue;

            highest = std::max(highest, (a.y * ofA + b.y * ofB + c.y * ofC) / total);
        }

    return highest;
}

bool isNear(float value, float expected, float tolerance = 0.05f)
{
    return std::abs(value - expected) < tolerance;
}

const Plot& parkPlot()
{
    static const auto plot = Plot {parkAvenue432, {{-2, -32}, {-2, -31}}};
    return plot;
}

const Plot& lexingtonPlot()
{
    static const auto plot =
        Plot {lexingtonAvenue601, {{0, -31}, {0, -30}, {1, -31}, {1, -30}}};
    return plot;
}

auto tPlaza = test("StreetLevel/aWalkerCrosses432sPlazaAtTheHeightDrawn") = []
{
    auto& plot = parkPlot();
    auto drawn = plot.drawn();
    auto numOnStone = 0;
    auto frame = 0;

    auto checkHeight = [&](const Movement::Walker& walker)
    {
        if (++frame % 20 != 0)
            return;

        auto [x, z] = walker.getPosition();
        auto point = PointXZ {(float) x, (float) z};
        auto ground = plot.world.getGround().levelAt(point);

        check(ground.has_value());
        numOnStone += ground && ground->surface == (int) World::Surface::Stone;
        check(isNear(
            plot.world.floorHeight(point), drawnHeightAt(drawn, point), 0.015f));
        check(isNear(
            (float) walker.getFloorHeight(), plot.world.floorHeight(point), 0.03f));
    };

    // In from the sidewalk of East 56th Street, between the planters and the cube.
    auto walker = plot.walkerAt({14.f, 33.f});
    plot.walk(walker, uptown, 20.f, checkHeight);
    check(isNear(plot.localOf(walker).x, 14.f));
    check(isNear(plot.localOf(walker).z, 13.f));

    // Along the front of the tower, over the border between the two tiles.
    walker = plot.walkerAt({-40.f, 27.5f});
    plot.walk(walker, east, 57.f, checkHeight);
    check(isNear(plot.localOf(walker).x, 17.f));
    check(isNear(plot.localOf(walker).z, 27.5f));

    check(numOnStone > 80);
};

auto tPlazaWalls = test("StreetLevel/whatStandsOn432sPlazaIsSolid") = []
{
    constexpr auto solid = std::array {PointXZ {-19.f, 14.f},
                                       PointXZ {30.f, 20.f},
                                       PointXZ {-32.5f, 22.7f},
                                       PointXZ {3.f, 17.4f}};

    auto& plot = parkPlot();

    for (auto local: solid)
        check(
            plot.world.getFootprints().contains(plot.landmark.frame.toWorld(local)));
};

auto tUnderTower = test("StreetLevel/aWalkerPassesUnder601Lexington") = []
{
    auto& plot = lexingtonPlot();
    auto ignore = [](const Movement::Walker&) {};

    // From the avenue's sidewalk to the atrium, between the core and the south leg.
    auto walker = plot.walkerAt({-60.f, 12.f});
    plot.walk(walker, east, 52.f, ignore);
    check(isNear(plot.localOf(walker).x, -8.f));
    check(isNear(plot.localOf(walker).z, 12.f));

    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;

    walker = plot.walkerAt({-60.f, -0.41f});
    plot.walk(walker, east, 5.f, ignore);
    check(isNear(plot.localOf(walker).x, -58.42f - clearance));

    walker = plot.walkerAt({-50.f, -0.41f});
    plot.walk(walker, east, 12.f, ignore);
    check(isNear(plot.localOf(walker).x, -42.1f - clearance));
};

auto tOverhang = test("StreetLevel/onlyWhatStandsOnTheGroundIsSolidUnder601") = []
{
    constexpr auto headroom = 30.f;

    auto& plot = lexingtonPlot();
    auto& landmark = plot.landmark;
    auto numOpen = 0;

    for (auto& tier: landmark.tiers)
        check(tier.bottom == 0.f || tier.bottom > headroom);

    for (auto x = -58.3f; x < -10.4f; x += 0.5f)
        for (auto z = -24.3f; z < 23.6f; z += 0.5f)
        {
            auto standsHere = [&](const Landmarks::Tier& tier)
            {
                auto bounds = Movement::PlanBounds::of(tier.outline);
                return tier.bottom == 0.f && x > bounds.lowest.x
                       && x < bounds.highest.x && z > bounds.lowest.z
                       && z < bounds.highest.z;
            };

            auto isSolid = std::ranges::any_of(landmark.tiers, standsHere);
            auto point = landmark.frame.toWorld({x, z});
            check(plot.world.getFootprints().contains(point) == isSolid);
            numOpen += !isSolid;
        }

    check(numOpen > 4000);
};

auto tOtherTiles = test("StreetLevel/pavingChangesNoOtherTile") = []
{
    auto changed = std::set<World::TileKey> {};

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        auto paved = tile;
        Landmarks::addPaving(paved);

        if (paved.ground.size() != tile.ground.size())
            changed.insert(tile.key);
    }

    check(changed
          == std::set<World::TileKey> {
              {-7, -27}, {-7, -26}, {-4, -28}, {-2, -32}, {-2, -31}, {-2, -7}});
};
} // namespace StreetLevelTests
