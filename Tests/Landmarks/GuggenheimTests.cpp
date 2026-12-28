#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <set>

namespace GuggenheimTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using Shapes::RoofDetailMesh;
using World::PointXZ;

constexpr auto museumBin = 1046946;
constexpr auto axis = PointXZ {11.44f, 0.57f};
constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto nothing = std::numeric_limits<float>::max();
constexpr auto numTurns = 6;

const Landmarks::Landmark& museum()
{
    return *Landmarks::findLandmark(museumBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

bool isMuseum(const World::Building& building)
{
    return building.bin == museumBin;
}

bool isNear(double value, double expected, double tolerance = 0.02)
{
    return std::abs(value - expected) < tolerance;
}

PointXZ localOf(PointXZ point)
{
    auto [centre, turn] = museum().frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;

    return {x * std::cos(turn) - z * std::sin(turn),
            x * std::sin(turn) + z * std::cos(turn)};
}

struct Triangle
{
    Triangle(const RoofDetailMesh& mesh, int first)
        : corners {mesh.vertices[(int) mesh.indices[first]].position,
                   mesh.vertices[(int) mesh.indices[first + 1]].position,
                   mesh.vertices[(int) mesh.indices[first + 2]].position}
    {
    }

    Vec3 facing() const
    {
        return cross(corners[1] - corners[0], corners[2] - corners[0]);
    }

    std::array<Vec3, 3> corners;
};

// In the museum's own axes, and above the terrain at its centre.
void addLocally(RoofDetailMesh& mesh, const Landmarks::SolidGroup& group)
{
    for (auto& place: group.places)
        Landmarks::addSolids(mesh, group.solids, place);
}

const RoofDetailMesh& rotunda()
{
    static const auto mesh = []
    {
        auto result = RoofDetailMesh {};
        addLocally(result, museum().solidGroups.front());
        return result;
    }();

    return mesh;
}

const RoofDetailMesh& allSolids()
{
    static const auto mesh = []
    {
        auto result = RoofDetailMesh {};
        Landmarks::addSolids(result, museum().solids, {museum().solidsAxis});

        for (auto& group: museum().solidGroups)
            addLocally(result, group);

        return result;
    }();

    return mesh;
}

// How far a ray gets before it meets the front of a triangle.
float metresTo(const RoofDetailMesh& mesh, const Vec3& from, const Vec3& direction)
{
    auto nearest = nothing;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto triangle = Triangle {mesh, first};
        auto& [a, b, c] = triangle.corners;
        auto facing = triangle.facing();
        auto towards = dot(facing, direction);

        if (towards >= 0.f)
            continue;

        auto distance = dot(facing, a - from) / towards;

        if (distance < 0.f || distance >= nearest)
            continue;

        auto point = from + direction * distance;
        auto isWithin = [&](const Vec3& start, const Vec3& end)
        {
            return dot(cross(end - start, point - start), facing)
                   >= -1e-4f * dot(facing, facing);
        };

        if (isWithin(a, b) && isWithin(b, c) && isWithin(c, a))
            nearest = distance;
    }

    return nearest;
}

float heightOver(const RoofDetailMesh& mesh, PointXZ point)
{
    constexpr auto above = 100.f;
    return above - metresTo(mesh, {point.x, above, point.z}, {0.f, -1.f, 0.f});
}

// Of the rotunda's outer wall, after so many turns from the side of 89th Street.
float radiusAt(float turns, float height)
{
    constexpr auto outside = 40.f;
    auto angle = pi * (1.f + 2.f * turns);
    auto outwards = Vec3 {std::cos(angle), 0.f, std::sin(angle)};
    auto from = Vec3 {axis.x, height, axis.z} + outwards * outside;

    return outside - metresTo(rotunda(), from, -outwards);
}

float rampHeight(float turns)
{
    return 0.522f + 3.64f * turns;
}

auto tSpiral = test("Guggenheim/theBandsClimbAndWidenUpwards") = []
{
    constexpr auto middleOfBand = 1.84f;
    constexpr auto middleOfRecess = 0.02f;

    for (auto step = 1; step < numTurns * 16; ++step)
    {
        auto turns = (float) step / 16.f + 0.01f;

        if (turns >= (float) numTurns)
            break;

        auto foot = 15.25f + 0.616f * turns;
        auto ramp = rampHeight(turns);
        check(isNear(radiusAt(turns, ramp + middleOfBand), foot + 0.29f, 0.07));

        if (turns > 1.f)
            check(
                isNear(radiusAt(turns, ramp + middleOfRecess), foot - 0.42f, 0.07));
    }

    // As somebody on Fifth Avenue sees them.
    for (auto turn = 1; turn < numTurns; ++turn)
    {
        auto lower = radiusAt((float) turn - 0.25f,
                              rampHeight((float) turn - 0.25f) + middleOfBand);
        auto upper = radiusAt((float) turn + 0.75f,
                              rampHeight((float) turn + 0.75f) + middleOfBand);
        check(isNear(upper - lower, 0.616, 0.03));
    }
};

auto tNoHoles = test("Guggenheim/theRotundaHasNoHoles") = []
{
    constexpr auto thinnest = 14.7f;
    constexpr auto parapet = 26.71f;

    for (auto step = 0; step < 90; ++step)
    {
        auto turns = ((float) step + 0.37f) / 90.f;

        for (auto height = -0.5f; height < parapet - 0.03f; height += 0.17f)
        {
            auto radius = radiusAt(turns, height);
            check(radius > thinnest);
            check(radius < 19.56f);
        }

        for (auto radius = 0.3f; radius < 18.9f; radius += 0.93f)
        {
            auto angle = 2.f * pi * turns;
            check(heightOver(rotunda(),
                             {axis.x + radius * std::cos(angle),
                              axis.z + radius * std::sin(angle)})
                  > 25.25f);
        }
    }
};

auto tSize = test("Guggenheim/isAsHighAndWideAsTheOriginal") = []
{
    check(isNear(heightOver(allSolids(), {axis.x + 0.2f, axis.z + 0.1f}), 29.29));
    check(isNear(heightOver(allSolids(), {axis.x + 13.33f, axis.z + 13.33f}), 26.7));
    check(isNear(heightOver(allSolids(), {-22.1f, 7.8f}), 18.44));
    check(isNear(heightOver(allSolids(), {-10.f, -9.f}), 41.94));
    check(isNear(heightOver(allSolids(), {25.5f, 16.5f}), 9.11));

    auto& tiers = museum().tiers;
    check(tiers.size() == 2);
    check(tiers.front().bottom == 0.f);
    check(isNear(tiers.front().top, 27.15));
    check(tiers.front().top == tiers.back().bottom);
    check(isNear(tiers.back().top, 41.92));

    for (auto& tier: tiers)
    {
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);
        check(tier.faces.size() == tier.outline.size());
    }

    auto numTriangles = allSolids().indices.size() / 3;
    check(numTriangles > 5000);
    check(numTriangles < 12000);
};

auto tPlace = test("Guggenheim/standsWhereTheSurveyHasIt") = []
{
    auto numFound = 0;

    for (auto& tile: World::TileArchive::embedded().loadAll())
        for (auto& building: tile.buildings)
        {
            if (!isMuseum(building))
                continue;

            ++numFound;
            auto lowest = PointXZ {1000.f, 1000.f};
            auto highest = PointXZ {-1000.f, -1000.f};

            for (auto point: building.outline)
            {
                auto [x, z] = localOf(point);
                lowest = {std::min(lowest.x, x), std::min(lowest.z, z)};
                highest = {std::max(highest.x, x), std::max(highest.z, z)};
            }

            check(isNear(lowest.x, -30.4, 1.0));
            check(isNear(highest.x, 30.6, 1.0));
            check(isNear(lowest.z, -19.5, 1.0));
            check(isNear(highest.z, 19.1, 1.0));
        }

    check(numFound == 1);
};

void checkClosedOutside(const Landmarks::Solid& solid, const Landmarks::Frame& place)
{
    using Position = std::array<float, 3>;
    auto mesh = RoofDetailMesh {};
    Landmarks::addSolids(mesh, {solid}, place);

    auto edges = std::map<std::pair<Position, Position>, int> {};
    auto anchor = mesh.vertices[0].position;
    auto volume = 0.0;
    auto numWrong = 0;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto triangle = Triangle {mesh, first};
        auto& corners = triangle.corners;
        auto normal = eacp::Maths::normalize(triangle.facing());
        volume += dot(corners[0] - anchor, triangle.facing()) / 6.0;

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto& from = corners[(std::size_t) corner];
            auto& to = corners[(std::size_t) ((corner + 1) % 3)];
            ++edges[{{from.x, from.y, from.z}, {to.x, to.y, to.z}}];
            --edges[{{to.x, to.y, to.z}, {from.x, from.y, from.z}}];

            auto& vertex = mesh.vertices[(int) mesh.indices[first + corner]];
            numWrong += !(dot(vertex.normal, normal) > 0.9f);
        }
    }

    check(volume > 0.0);
    check(numWrong == 0);
    check(std::ranges::all_of(edges, [](auto& edge) { return edge.second == 0; }));
}

auto tClosed = test("Guggenheim/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto& solid: museum().solids)
        checkClosedOutside(solid, {museum().solidsAxis});

    for (auto& group: museum().solidGroups)
        for (auto& place: group.places)
            for (auto& solid: group.solids)
                checkClosedOutside(solid, place);
};

auto tGround = test("Guggenheim/noGapShowsAboveTheGround") = []
{
    constexpr auto foundation = -0.6f;
    auto base = terrain().heightAt(museum().frame.centre);

    for (auto& walls: museum().streetWalls)
        for (auto corner: walls)
            check(terrain().heightAt(museum().frame.toWorld(corner)) - base
                  > foundation + 0.05f);
};

struct Neighbourhood
{
    static eacp::Vector<World::Tile> opened()
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        tiles.eraseIf([](const World::Tile& tile)
                      { return std::ranges::none_of(tile.buildings, isMuseum); });

        for (auto& tile: tiles)
            Landmarks::openStreetLevel(tile.buildings);

        return tiles;
    }

    // Where someone ends who walks straight on, in the museum's own metres.
    PointXZ walkedFrom(PointXZ start, double yaw, double metres) const
    {
        constexpr auto frame = 1.0 / 60.0;
        auto [x, z] = museum().frame.toWorld(start);
        auto walker = Movement::Walker {world, {x, z}};
        auto input =
            Movement::WalkerInput {.forward = 1.0, .yaw = yaw - museum().frame.turn};
        auto numFrames =
            (int) std::ceil(metres / (Movement::Walker::walkSpeed * frame));

        for (auto index = 0; index < numFrames; ++index)
            walker.update(world, input, frame);

        return localOf(walker.getPosition().rounded());
    }

    eacp::Vector<World::Tile> tiles = opened();
    Movement::CollisionWorld world {Movement::GroundLevels {tiles},
                                    Movement::Footprints {tiles},
                                    World::Terrain::embedded()};
};

auto tStopped = test("Guggenheim/aWalkerIsStoppedByItsWalls") = []
{
    constexpr auto clearance = Movement::CollisionWorld::wallClearance;
    constexpr auto awayFromFifth = 0.0;
    constexpr auto alongFifth = std::numbers::pi * 0.5;
    auto block = Neighbourhood {};

    auto frontReached = [&](float across)
    { return block.walkedFrom({across, 22.f}, awayFromFifth, 14.0).z; };

    check(isNear(frontReached(-1.8f), 17.18 + clearance, 0.12));
    check(isNear(frontReached(-12.f), 14.245 + clearance, 0.12));
    check(isNear(frontReached(axis.x), axis.z + 15.41 + clearance, 0.12));
    check(isNear(frontReached(24.f), 14.4 + clearance, 0.12));

    auto on89th = block.walkedFrom({-34.f, -9.f}, alongFifth, 10.0);
    check(isNear(on89th.x, -30.38 - clearance, 0.12));
};

auto tPassed = test("Guggenheim/aWalkerPassesAlongItsFront") = []
{
    constexpr auto alongFifth = std::numbers::pi * 0.5;
    auto block = Neighbourhood {};
    auto reached = block.walkedFrom({-26.f, 17.9f}, alongFifth, 52.0);
    check(isNear(reached.x, 26.0, 0.5));
    check(isNear(reached.z, 17.9, 0.5));
};

template <typename Vertices>
auto positionsOf(const Vertices& vertices)
{
    auto positions = std::multiset<std::array<float, 3>> {};

    for (auto& vertex: vertices)
        positions.insert({vertex.position.x, vertex.position.y, vertex.position.z});

    return positions;
}

auto tRest = test("Guggenheim/replacesTheOldBuildingAndNothingElse") = []
{
    auto colours = City::BuildingColours::embedded();

    for (auto& tile: World::TileArchive::embedded().loadAll())
    {
        if (std::ranges::none_of(tile.buildings, isMuseum))
            continue;

        auto others = tile;
        others.buildings.eraseIf(isMuseum);

        auto drawn = City::meshesOf({tile, {}, {}}, terrain(), colours);
        auto without = City::meshesOf({others, {}, {}}, terrain(), colours);

        auto numTowerWalls = 0;

        for (auto& tier: museum().tiers)
            numTowerWalls += tier.outline.size();

        auto walls = positionsOf(drawn.walls.vertices);
        auto otherWalls = positionsOf(without.walls.vertices);
        check((int) walls.size() == (int) otherWalls.size() + 4 * numTowerWalls);
        check(std::ranges::includes(walls, otherWalls));

        auto roofs = positionsOf(drawn.groundAndRoofs.vertices);
        auto otherRoofs = positionsOf(without.groundAndRoofs.vertices);
        check(roofs.size() > otherRoofs.size());
        check(std::ranges::includes(roofs, otherRoofs));

        check(drawn.roofDetails.waterTanks.vertices.size()
              == without.roofDetails.waterTanks.vertices.size());
    }
};
} // namespace GuggenheimTests
