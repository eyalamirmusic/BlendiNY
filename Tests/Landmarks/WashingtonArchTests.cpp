#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <set>

namespace WashingtonArchTests
{
using namespace nano;
using namespace blendiny;
using eacp::Maths::Vec3;
using World::PointXZ;

constexpr auto archBin = 1088400;
constexpr auto archTile = World::TileKey {-2, -7};

constexpr auto downtown = std::numbers::pi;
constexpr auto east = std::numbers::pi * 0.5;

const Landmarks::Landmark& arch()
{
    return *Landmarks::findLandmark(archBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

World::Tile surveyedTile()
{
    return World::TileArchive::embedded().load(archTile);
}

PointXZ localOf(PointXZ point)
{
    auto [centre, turn] = arch().frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;

    return {x * std::cos(turn) - z * std::sin(turn),
            x * std::sin(turn) + z * std::cos(turn)};
}

bool isNear(double value, double expected, double tolerance = 0.02)
{
    return std::abs(value - expected) < tolerance;
}

const Movement::CollisionWorld& square()
{
    static const auto world = []
    {
        auto tiles = eacp::Vector<World::Tile> {surveyedTile()};
        Landmarks::openStreetLevel(tiles[0].buildings);
        Landmarks::addPaving(tiles[0]);

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    return world;
}

// Where someone ends who walks straight on, in the arch's own metres.
PointXZ walkedFrom(PointXZ start, double yaw, double metres)
{
    constexpr auto frame = 1.0 / 60.0;

    auto [x, z] = arch().frame.toWorld(start);
    auto walker = Movement::Walker {square(), {x, z}};
    auto input =
        Movement::WalkerInput {.forward = 1.0, .yaw = yaw - arch().frame.turn};
    auto numFrames = (int) std::ceil(metres / (Movement::Walker::walkSpeed * frame));

    for (auto index = 0; index < numFrames; ++index)
        walker.update(square(), input, frame);

    return localOf(walker.getPosition().rounded());
}

Shapes::RoofDetailMesh meshOf(const eacp::Vector<Landmarks::Solid>& solids)
{
    auto landmark = arch();
    landmark.solids = solids;
    auto mesh = Shapes::RoofDetailMesh {};
    Landmarks::addSolids(mesh, landmark, terrain());
    return mesh;
}

struct Triangle
{
    Triangle(const Shapes::RoofDetailMesh& mesh, int first)
        : corners {mesh.vertices[(int) mesh.indices[first]].position,
                   mesh.vertices[(int) mesh.indices[first + 1]].position,
                   mesh.vertices[(int) mesh.indices[first + 2]].position}
    {
    }

    Vec3 normal() const
    {
        return eacp::Maths::normalize(
            cross(corners[1] - corners[0], corners[2] - corners[0]));
    }

    std::array<Vec3, 3> corners;
};

bool hasOnlySharedEdges(const Shapes::RoofDetailMesh& mesh)
{
    using Position = std::array<float, 3>;
    auto edges = std::map<std::pair<Position, Position>, int> {};

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corners = Triangle {mesh, first}.corners;
        auto positionOf = [&](int corner)
        {
            auto& [x, y, z] = corners[(std::size_t) (corner % 3)];
            return Position {x, y, z};
        };

        for (auto corner = 0; corner < 3; ++corner)
        {
            ++edges[{positionOf(corner), positionOf(corner + 1)}];
            --edges[{positionOf(corner + 1), positionOf(corner)}];
        }
    }

    return !edges.empty()
           && std::ranges::all_of(edges,
                                  [](auto& edge) { return edge.second == 0; });
}

auto tPlace = test("WashingtonArch/standsInTheMiddleOfTheSurveyedOutline") = []
{
    auto tile = surveyedTile();
    auto found = std::ranges::find(tile.buildings, archBin, &World::Building::bin);
    check(found != tile.buildings.end());

    auto lowest = PointXZ {1000.f, 1000.f};
    auto highest = PointXZ {-1000.f, -1000.f};

    for (auto point: found->outline)
    {
        auto [x, z] = localOf(point);
        lowest = {std::min(lowest.x, x), std::min(lowest.z, z)};
        highest = {std::max(highest.x, x), std::max(highest.z, z)};
    }

    check(isNear(lowest.x + highest.x, 0.0));
    check(isNear(lowest.z + highest.z, 0.0));
};

auto tClosed = test("WashingtonArch/everyPartIsClosedAndFacesOutwards") = []
{
    for (auto& solid: arch().solids)
    {
        auto mesh = meshOf({solid});
        check(hasOnlySharedEdges(mesh));

        auto anchor = mesh.vertices[0].position;
        auto volume = 0.0;
        auto numWrong = 0;

        for (auto first = 0; first < mesh.indices.size(); first += 3)
        {
            auto triangle = Triangle {mesh, first};
            auto& [a, b, c] = triangle.corners;
            volume += dot(a - anchor, cross(b - anchor, c - anchor)) / 6.0;

            for (auto corner = 0; corner < 3; ++corner)
            {
                auto& vertex = mesh.vertices[(int) mesh.indices[first + corner]];
                numWrong += dot(vertex.normal, triangle.normal()) < 0.9f;
            }
        }

        check(volume > 0.0);
        check(numWrong == 0);
    }
};

auto tSize = test("WashingtonArch/isAsHighAndWideAsTheOriginal") = []
{
    auto mesh = meshOf(arch().solids);
    auto base = terrain().heightAt(arch().frame.centre);
    auto top = 0.f;
    auto furthest = 0.f;

    for (auto& vertex: mesh.vertices)
    {
        auto& [x, y, z] = vertex.position;
        top = std::max(top, y - base);
        furthest = std::max(furthest, std::abs(localOf({x, z}).x));
    }

    check(isNear(top, 22.403));
    check(isNear(furthest, 9.5954));
    check(mesh.indices.size() / 3 < 5000);
};

auto tFoot = test("WashingtonArch/noGapShowsAboveTheGround") = []
{
    constexpr auto foundation = 0.6f;
    auto base = terrain().heightAt(arch().frame.centre);

    for (auto& walls: arch().streetWalls)
        for (auto corner: walls)
            check(square().floorHeight(arch().frame.toWorld(corner))
                  > base - foundation + 0.05f);
};

auto tFloor = test("WashingtonArch/thePavingRunsThroughWithoutAStep") = []
{
    auto heightAt = [](PointXZ local)
    { return square().floorHeight(arch().frame.toWorld(local)); };

    for (auto across: {-10.5f, -9.f, -4.f, 0.f, 4.f, 9.5f, 11.f})
        for (auto z = -6.f; z < 7.f; z += 0.1f)
            check(std::abs(heightAt({across, z + 0.1f}) - heightAt({across, z}))
                  < 0.03f);
};

// A body is also kept out of the mouldings, which reach into the opening.
auto tOpening = test("WashingtonArch/nothingHangsInTheOpening") = []
{
    constexpr auto headroom = 9.7f;
    auto mesh = meshOf(arch().solids);
    auto base = terrain().heightAt(arch().frame.centre);
    auto numInside = 0;

    for (auto& vertex: mesh.vertices)
    {
        auto& [x, y, z] = vertex.position;
        numInside += std::abs(localOf({x, z}).x) < 4.2f && y - base < headroom;
    }

    check(numInside == 0);
};

auto tThrough = test("WashingtonArch/aWalkerPassesThroughTheOpening") = []
{
    for (auto across: {-3.9f, 0.f, 3.9f})
    {
        auto south = walkedFrom({across, -12.f}, downtown, 24.f);
        check(isNear(south.x, across, 0.05));
        check(isNear(south.z, 12.0, 0.1));

        auto north = walkedFrom({across, 12.f}, 0.0, 24.f);
        check(isNear(north.x, across, 0.05));
        check(isNear(north.z, -12.0, 0.1));
    }
};

auto tStopped = test("WashingtonArch/thePiersStopAWalker") = []
{
    constexpr auto clearance = Movement::CollisionWorld::wallClearance;
    constexpr auto pierMiddle = 6.6167f;

    for (auto side: {-1.f, 1.f})
    {
        auto fromPark = walkedFrom({side * pierMiddle, 9.f}, 0.0, 15.0);
        check(isNear(fromPark.z, 3.0018 + clearance, 0.12));

        auto fromAvenue = walkedFrom({side * pierMiddle, -9.f}, downtown, 15.0);
        check(isNear(fromAvenue.z, -3.9513 - clearance, 0.12));

        auto fromInside = walkedFrom({0.f, 0.f}, side * east, 8.0);
        check(isNear(fromInside.x, side * (4.288 - clearance), 0.12));

        auto fromOutside = walkedFrom({side * 13.f, 0.f}, -side * east, 8.0);
        check(isNear(fromOutside.x, side * (8.9454 + clearance), 0.12));
    }
};

using Positions = std::multiset<std::array<float, 3>>;

template <typename Vertices>
Positions positionsOf(const Vertices& vertices)
{
    auto positions = Positions {};

    for (auto& vertex: vertices)
        positions.insert({vertex.position.x, vertex.position.y, vertex.position.z});

    return positions;
}

auto tRest = test("WashingtonArch/theRestOfTheCityStaysTheSame") = []
{
    auto colours = City::BuildingColours::embedded();
    auto isArch = [](const World::Building& building)
    { return building.bin == archBin; };

    for (auto& tile: World::TileArchive::embedded().loadAll())
        check(std::ranges::count_if(tile.buildings, isArch)
              == (tile.key == archTile ? 1 : 0));

    auto tile = surveyedTile();
    auto others = tile;
    others.buildings.eraseIf(isArch);

    auto drawn = City::meshesOf({tile, {}, {}}, terrain(), colours);
    auto without = City::meshesOf({others, {}, {}}, terrain(), colours);

    // Nothing is left of the row house.
    check(positionsOf(drawn.walls.vertices) == positionsOf(without.walls.vertices));
    check(drawn.walls.buildings.size() == without.walls.buildings.size());

    auto rest = positionsOf(without.groundAndRoofs.vertices);
    rest.merge(positionsOf(meshOf(arch().solids).vertices));
    check(positionsOf(drawn.groundAndRoofs.vertices) == rest);
};
} // namespace WashingtonArchTests
