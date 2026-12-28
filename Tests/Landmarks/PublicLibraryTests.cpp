#include <blendiny/City/CityMeshes.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Landmarks/SolidShapes.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/Shapes/Rings.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>

namespace PublicLibraryTests
{
using namespace nano;
using namespace blendiny;
using Shapes::RoofDetailMesh;
using Shapes::Vec3;
using World::PointXZ;

constexpr auto libraryBin = 1034194;
constexpr auto libraryTile = World::TileKey {-3, -24};
constexpr auto archMiddles = std::array {-7.5f, 0.f, 7.5f};
constexpr auto columnAxes = std::array {2.934f, 4.55f, 10.851f};
constexpr auto porchFront = 43.378f;
constexpr auto flankMiddle = -2.721f;
constexpr auto halfTurn = std::numbers::pi_v<float>;
constexpr auto nowhere = std::numeric_limits<float>::lowest();

const Landmarks::Landmark& library()
{
    return *Landmarks::findLandmark(libraryBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

float baseHeight()
{
    return terrain().heightAt(library().frame.centre);
}

bool isNear(double a, double b, double tolerance = 0.01)
{
    return std::abs(a - b) < tolerance;
}

bool isLibrary(const World::Building& building)
{
    return building.bin == libraryBin;
}

PointXZ localOf(PointXZ point)
{
    auto& [centre, turn] = library().frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;
    auto cosine = std::cos(turn);
    auto sine = std::sin(turn);

    return {x * cosine - z * sine, x * sine + z * cosine};
}

// The solids alone, in the library's axes and above its sidewalks.
const RoofDetailMesh& solids()
{
    static const auto mesh = []
    {
        auto result = RoofDetailMesh {};
        Landmarks::addSolids(result, library(), terrain());

        for (auto& vertex: result.vertices)
        {
            auto [x, z] = localOf({vertex.position.x, vertex.position.z});
            vertex.position = {x, vertex.position.y - baseHeight(), z};
        }

        return result;
    }();

    return mesh;
}

// How far from the centre the first solid is that somebody sees who looks at the side
// that is this far round from the front. `x` is to the right for them.
float outermostAt(float turn, float x, float height)
{
    auto& mesh = solids();
    auto furthest = nowhere;
    auto cosine = std::cos(turn);
    auto sine = std::sin(turn);

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        {
            auto at = mesh.vertices[(int) mesh.indices[first + index]].position;
            return Vec3 {
                at.x * cosine - at.z * sine, at.y, at.x * sine + at.z * cosine};
        };

        auto a = corner(0);
        auto b = corner(1);
        auto c = corner(2);

        auto side = [&](const Vec3& from, const Vec3& to)
        {
            return (to.x - from.x) * (height - from.y)
                   - (to.y - from.y) * (x - from.x);
        };

        auto ofA = side(b, c);
        auto ofB = side(c, a);
        auto ofC = side(a, b);
        auto [least, most] = std::minmax({ofA, ofB, ofC});
        auto total = ofA + ofB + ofC;

        if ((least < 0.f && most > 0.f) || std::abs(total) < 1e-4f)
            continue;

        furthest = std::max(furthest, (a.z * ofA + b.z * ofB + c.z * ofC) / total);
    }

    return furthest;
}

// From Fifth Avenue.
float frontAt(float x, float height)
{
    return outermostAt(0.f, x, height);
}

auto tArches = test("PublicLibrary/threeDeepArchesOpenBetweenColumns") = []
{
    constexpr auto deepest = 38.2f;

    for (auto middle: archMiddles)
    {
        for (auto across: {-2.f, -1.3f, 1.3f, 2.f})
            check(frontAt(middle + across, 13.f) < deepest);

        for (auto height: {5.5f, 14.8f})
            check(frontAt(middle + 1.f, height) < deepest);

        check(frontAt(middle + 0.7f, 15.6f) > porchFront);
    }

    for (auto pier: {-3.75f, 3.75f})
        check(isNear(frontAt(pier, 13.f), porchFront));
};

auto tColumns = test("PublicLibrary/sixColumnsStandBeforeTheArches") = []
{
    for (auto side: {-1.f, 1.f})
        for (auto axis: columnAxes)
        {
            check(isNear(frontAt(side * axis, 11.f), 43.852, 0.02));
            check(isNear(frontAt(side * axis, 5.f), 44.14));
            check(isNear(frontAt(side * axis, 16.55f), 44.066));
        }
};

auto tStatues = test("PublicLibrary/aStatueStandsOverEachColumn") = []
{
    for (auto x: {-10.552f, -4.55f, -3.001f, 3.001f, 4.55f, 10.552f})
        check(frontAt(x, 22.f) > 44.9f);

    check(frontAt(0.f, 22.f) < 44.6f);
};

auto tWings = test("PublicLibrary/fiveArchedWindowsOpenInEachWing") = []
{
    constexpr auto wall = 37.9f;
    auto windows =
        std::ranges::count_if(library().solidGroups,
                              [](auto& group) { return group.places.size() == 10; });
    check(windows == 2);

    for (auto side: {-1.f, 1.f})
        for (auto bay = 0; bay < 5; ++bay)
        {
            auto window = side * (24.14f + 7.32f * (float) bay);
            auto column = side * (27.76f + 7.32f * (float) bay);

            check(isNear(frontAt(window + 0.4f, 10.f), wall + 0.05));
            check(isNear(frontAt(window + 0.4f, 14.f), 37.94));
            check(isNear(frontAt(window + 2.34f, 8.f), wall + 0.47));
            check(isNear(frontAt(column, 11.f), 38.957, 0.02));
        }
};

auto tSlits = test("PublicLibrary/sixtyOneSlitsLightTheStacksAtTheBack") = []
{
    constexpr auto wall = 43.344f;
    constexpr auto pitch = 1.461f;

    for (auto slit = -30; slit <= 30; ++slit)
    {
        auto x = pitch * (float) slit;

        for (auto height: {3.6f, 10.f, 16.9f})
            for (auto across: {-0.44f, 0.f, 0.44f})
                check(
                    isNear(outermostAt(halfTurn, x + across, height), wall + 0.31));

        check(isNear(outermostAt(halfTurn, x + pitch * 0.5f, 10.f), wall + 0.443));
    }
};

auto tBackWindows = test("PublicLibrary/nineArchedWindowsStandOverTheSlits") = []
{
    constexpr auto wall = 43.344f;

    for (auto bay = -4; bay <= 4; ++bay)
    {
        auto x = 9.81f * (float) bay;
        check(isNear(outermostAt(halfTurn, x + 0.4f, 24.f), wall + 0.05));
        check(isNear(outermostAt(halfTurn, x + 0.4f, 29.9f), wall + 0.05));
        check(outermostAt(halfTurn, x + 2.75f, 24.f) > wall + 0.25f);
    }
};

auto tFlanks = test("PublicLibrary/elevenBaysOfWindowsOpenInEachFlank") = []
{
    constexpr auto wall = 58.89f;

    for (auto side: {-1.f, 1.f})
        for (auto bay = -5; bay <= 5; ++bay)
        {
            auto x = -side * flankMiddle + 7.218f * (float) bay;
            auto turn = side * halfTurn * 0.5f;

            for (auto height: {7.f, 10.9f, 24.f, 29.9f})
                check(isNear(outermostAt(turn, x + 0.4f, height), wall + 0.05));

            check(isNear(outermostAt(turn, x + 0.4f, 14.3f), wall + 0.06));
            check(outermostAt(turn, x + 2.47f, 8.f) > wall + 0.25f);
            check(outermostAt(turn, x + 0.4f, 1.3f) > wall + 0.07f);
        }
};

auto tSteps = test("PublicLibrary/stepsRiseToTheTerraceAndToTheDoors") = []
{
    for (auto tread = 0; tread < 9; ++tread)
        check(isNear(frontAt(0.f, 1.53f - 0.17f * ((float) tread + 0.5f)),
                     66.244 + 3.94 / 9.0 * (tread + 1)));

    for (auto tread = 0; tread < 18; ++tread)
        check(isNear(frontAt(0.f, 4.608f - 3.08f / 18.f * ((float) tread + 0.5f)),
                     46.409 + 7.6 / 18.0 * (tread + 1)));

    for (auto x: {-58.f, -30.f, 30.f, 58.f})
        check(isNear(frontAt(x, 1.f), 66.244));
};

constexpr auto lionAxis = 16.78f;
constexpr auto lionCentre = 64.936f;
constexpr auto pedestalTop = 4.064f;

bool isOverPedestal(const Vec3& point, float side)
{
    return std::abs(point.x - side * lionAxis) < 1.f
           && std::abs(point.z - lionCentre) < 2.f;
}

auto tLions = test("PublicLibrary/aLionLiesOnAPedestalOnEachSideOfTheSteps") = []
{
    constexpr auto terraceTop = 1.528f;

    for (auto side: {-1.f, 1.f})
    {
        auto lion = EACPModels::Bounds {};
        auto lowest = std::numeric_limits<float>::max();

        for (auto& vertex: solids().vertices)
            if (isOverPedestal(vertex.position, side))
            {
                lowest = std::min(lowest, vertex.position.y);

                if (vertex.position.y > pedestalTop)
                    lion.include(vertex.position);
            }

        check(lowest < 0.f);
        check(isNear(lion.maximum.y - pedestalTop, 1.96, 0.05));
        check(isNear(lion.maximum.z - lion.minimum.z, 3.58, 0.05));
        check(isNear((lion.maximum.x + lion.minimum.x) * 0.5, side * lionAxis, 0.1));

        for (auto height = 0.05f; height < pedestalTop + 1.8f; height += 0.1f)
            check(frontAt(side * lionAxis, height) > lionCentre + 0.5f);

        for (auto paw: {-0.42f, 0.42f})
            check(frontAt(side * lionAxis + paw, pedestalTop + 0.1f)
                  > lionCentre + 1.7f);

        check(frontAt(side * lionAxis, pedestalTop + 1.35f) > lionCentre + 1.2f);
        check(frontAt(side * lionAxis, terraceTop + 1.f) > lionCentre + 1.7f);
    }
};

auto tHeights = test("PublicLibrary/isAsHighAndWideAsTheOriginal") = []
{
    auto bounds = EACPModels::Bounds {};

    for (auto& vertex: solids().vertices)
        bounds.include(vertex.position);

    check(isNear(bounds.maximum.y, 38.18));
    check(isNear(bounds.minimum.y, -0.6));
    check(isNear(bounds.maximum.x, 60.197));
    check(isNear(bounds.minimum.x, -60.197));
    check(isNear(bounds.maximum.z, 70.184));
    check(isNear(bounds.minimum.z, -44.261));

    auto highest = std::ranges::max(
        solids().vertices, {}, [](auto& vertex) { return vertex.position.y; });
    check(isNear(highest.position.z, -30.0, 0.2));
    check(std::abs(highest.position.x) < 34.3f);

    constexpr auto atticTop = 25.768;
    auto inAttic = nowhere;

    for (auto& vertex: solids().vertices)
        if (vertex.position.z > 40.f)
            inAttic = std::max(inAttic, vertex.position.y);

    check(isNear(inAttic, atticTop));
};

void checkClosed(const Landmarks::Solid& solid, const Landmarks::Frame& axis)
{
    using Position = std::array<float, 3>;
    auto mesh = RoofDetailMesh {};
    Landmarks::addSolids(mesh, {solid}, axis);

    auto edges = std::map<std::pair<Position, Position>, int> {};
    auto middle = mesh.vertices.front().position;
    auto volume = 0.f;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        { return mesh.vertices[(int) mesh.indices[first + index % 3]].position; };

        for (auto index = 0; index < 3; ++index)
        {
            auto from = corner(index);
            auto to = corner(index + 1);
            ++edges[{{from.x, from.y, from.z}, {to.x, to.y, to.z}}];
            --edges[{{to.x, to.y, to.z}, {from.x, from.y, from.z}}];
        }

        volume +=
            dot(corner(0) - middle, cross(corner(1) - middle, corner(2) - middle));
    }

    check(volume > 0.f);
    check(std::ranges::all_of(edges, [](auto& edge) { return edge.second == 0; }));
}

auto tClosed = test("PublicLibrary/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto& solid: library().solids)
        checkClosed(solid, {});

    for (auto& group: library().solidGroups)
        for (auto& solid: group.solids)
            checkClosed(solid, group.places.front());
};

auto tBody = test("PublicLibrary/plainWallsCloseTheFlanksAndTheBack") = []
{
    auto& tiers = library().tiers;

    for (auto& tier: tiers)
    {
        check(tier.top > tier.bottom);
        check(tier.faces.size() == tier.outline.size());
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);

        for (auto& face: tier.faces)
            check(face.frontage == Shapes::Frontage::partyWall);
    }

    for (auto x = -58.8f; x < 58.85f; x += 1.4f)
        for (auto z = -43.3f; z < 37.5f; z += 1.6f)
            check(std::ranges::any_of(tiers,
                                      [&](auto& tier)
                                      {
                                          return tier.bottom == 0.f
                                                 && tier.top > 24.f
                                                 && Movement::isInside(tier.outline,
                                                                       {x, z});
                                      }));
};

auto tGround = test("PublicLibrary/itsWallsReachTheGround") = []
{
    for (auto& ring: library().streetWalls)
        for (auto corner: ring)
            check(isNear(terrain().heightAt(library().frame.toWorld(corner)),
                         baseHeight(),
                         0.02));

    for (auto x = -59.1f; x < 59.15f; x += 0.7f)
        check(frontAt(x, 0.01f) > 37.8f);
};

auto tReplaced = test("PublicLibrary/replacesTheOldBlockAndItsWindows") = []
{
    auto colours = City::BuildingColours::embedded();
    auto tile = World::TileArchive::embedded().load(libraryTile);
    auto whole = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(library().bins.size() == 1);
    check(std::ranges::count_if(tile.buildings, isLibrary) == 1);
    tile.buildings.eraseIf(isLibrary);
    auto others = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(whole.walls.buildings.size()
          == others.walls.buildings.size() + library().tiers.size());

    auto numTriangles =
        (whole.groundAndRoofs.indices.size() - others.groundAndRoofs.indices.size()
         + whole.walls.indices.size() - others.walls.indices.size())
        / 3;
    check(numTriangles > solids().indices.size() / 3);
    eacp::LOG("The Public Library has ", numTriangles, " triangles");
    check(numTriangles < 50000);
};

// Walks along the library's own axes for longer than it takes to reach a wall.
PointXZ endOfWalk(PointXZ start, double yaw)
{
    constexpr auto frame = 1.0 / 60.0;
    constexpr auto numFrames = 900;

    static const auto world = []
    {
        auto tiles = eacp::Vector<World::Tile> {};

        for (auto i = -1; i <= 1; ++i)
            for (auto j = -1; j <= 1; ++j)
            {
                auto key = World::TileKey {libraryTile.i + i, libraryTile.j + j};
                auto& tile = tiles.create();
                tile = World::TileArchive::embedded().load(key);
                tile.buildings.eraseIf([](auto& building)
                                       { return !isLibrary(building); });
                Landmarks::openStreetLevel(tile.buildings);
            }

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    auto [x, z] = library().frame.toWorld(start);
    auto walker = Movement::Walker {world, {x, z}};

    for (auto index = 0; index < numFrames; ++index)
        walker.update(
            world, {.forward = 1.0, .yaw = yaw - library().frame.turn}, frame);

    auto position = walker.getPosition();
    return localOf({(float) position.x, (float) position.z});
}

auto tSolid = test("PublicLibrary/aWalkerIsStoppedByItsWalls") = []
{
    constexpr auto towardsPark = 0.0;
    constexpr auto towardsFifth = std::numbers::pi;
    constexpr auto uptown = std::numbers::pi * 0.5;
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto nearly = 0.05f;

    for (auto x: {-12.f, 0.f, 12.f})
        check(
            isNear(endOfWalk({x, 78.f}, towardsPark).z, 70.19f + clearance, nearly));

    for (auto side: {-1.f, 1.f})
        check(isNear(endOfWalk({side * 17.f, 75.f}, towardsPark).z,
                     lionCentre + 2.149f + clearance,
                     nearly));

    for (auto x: {-50.f, -20.f, 20.f, 50.f})
    {
        check(isNear(
            endOfWalk({x, 75.f}, towardsPark).z, 66.244f + clearance, nearly));
        check(isNear(
            endOfWalk({x, -53.f}, towardsFifth).z, -44.05f - clearance, nearly));
    }

    for (auto side: {-1.f, 1.f})
        for (auto [z, wall]: {std::pair {10.f, 59.27f},
                              std::pair {flankMiddle, 59.8f},
                              std::pair {50.f, 59.629f}})
            check(isNear(endOfWalk({side * 68.f, z}, -side * uptown).x,
                         side * (wall + clearance),
                         nearly));
};
} // namespace PublicLibraryTests
