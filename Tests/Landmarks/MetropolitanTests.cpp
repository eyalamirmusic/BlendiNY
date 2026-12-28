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

namespace MetropolitanTests
{
using namespace nano;
using namespace blendiny;
using Shapes::RoofDetailMesh;
using Shapes::Vec3;
using World::PointXZ;

constexpr auto museumBin = 1083810;
constexpr auto museumTile = World::TileKey {-5, -45};
constexpr auto archMiddles = std::array {-17.8f, 0.f, 17.8f};
constexpr auto nowhere = std::numeric_limits<float>::lowest();

const Landmarks::Landmark& museum()
{
    return *Landmarks::findLandmark(museumBin);
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

float baseHeight()
{
    return terrain().heightAt(museum().frame.centre);
}

bool isNear(double a, double b, double tolerance)
{
    return std::abs(a - b) < tolerance;
}

bool isMuseum(const World::Building& building)
{
    return building.bin == museumBin;
}

PointXZ localOf(PointXZ point)
{
    auto& [centre, turn] = museum().frame;
    auto x = point.x - centre.x;
    auto z = point.z - centre.z;
    auto cosine = std::cos(turn);
    auto sine = std::sin(turn);

    return {x * cosine - z * sine, x * sine + z * cosine};
}

// The solids alone, in the museum's axes and above its plaza.
const RoofDetailMesh& solids()
{
    static const auto mesh = []
    {
        auto result = RoofDetailMesh {};
        Landmarks::addSolids(result, museum(), terrain());

        for (auto& vertex: result.vertices)
        {
            auto [x, z] = localOf({vertex.position.x, vertex.position.z});
            vertex.position = {x, vertex.position.y - baseHeight(), z};
        }

        return result;
    }();

    return mesh;
}

// The largest z of the solids at x and y, in axes that `turned` changes them to.
float nearestAt(float x, float height, Vec3 (*turned)(const Vec3&))
{
    auto& mesh = solids();
    auto furthest = nowhere;

    for (auto first = 0; first < mesh.indices.size(); first += 3)
    {
        auto corner = [&](int index)
        {
            return turned(mesh.vertices[(int) mesh.indices[first + index]].position);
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

// How far forward the first solid is that somebody on Fifth Avenue sees there.
float frontAt(float x, float height)
{
    return nearestAt(x, height, [](const Vec3& point) { return point; });
}

// The same for somebody in the park, whose first solid has the smallest z.
float parkSideAt(float x, float height)
{
    return -nearestAt(x,
                      height,
                      [](const Vec3& point)
                      { return Vec3 {point.x, point.y, -point.z}; });
}

// The largest x, from uptown.
float uptownSideAt(float z, float height)
{
    return nearestAt(z,
                     height,
                     [](const Vec3& point)
                     { return Vec3 {point.z, point.y, point.x}; });
}

float roofAt(float x, float z)
{
    return nearestAt(
        x, z, [](const Vec3& point) { return Vec3 {point.x, point.z, point.y}; });
}

auto tArches = test("Metropolitan/threeArchesOpenBetweenFourPairsOfColumns") = []
{
    constexpr auto lunette = 16.f;
    constexpr auto wall = 84.35f;

    for (auto middle: archMiddles)
    {
        for (auto across: {-2.5f, -0.6f, 0.6f, 2.5f})
            check(frontAt(middle + across, lunette) < wall - 0.5f);

        check(frontAt(middle + 0.01f, 20.f) > wall);
    }

    for (auto pair: {-26.7f, -8.9f, 8.9f, 26.7f})
    {
        for (auto across: {-2.64f, 2.64f})
            check(isNear(frontAt(pair + across, lunette), 87.17, 0.05));

        check(isNear(frontAt(pair + 0.01f, lunette), wall, 0.01));
    }
};

auto tHeights = test("Metropolitan/theUncarvedBlocksAreItsHighestPoints") = []
{
    auto highest = std::ranges::max(
        solids().vertices, {}, [](auto& vertex) { return vertex.position.y; });
    check(isNear(highest.position.y, 28.4, 0.05));
    check(highest.position.z > 86.f);
};

auto tSteps = test("Metropolitan/theStepsClimbToTheDoors") = []
{
    constexpr auto numSteps = 21;
    constexpr auto riser = 0.172f;
    auto before = 103.07f;

    for (auto step = 0; step < numSteps; ++step)
    {
        auto front = frontAt(0.3f, 0.044f + riser * ((float) step - 0.5f));
        check(front < before);
        check(front > 90.6f);
        before = front;
    }

    check(isNear(frontAt(0.3f, 0.02f), 103.06, 0.01));
    check(isNear(frontAt(0.3f, 3.6f), 90.62, 0.01));
};

auto tLowRoofs = test("Metropolitan/theRoofsTowardsTheParkAreLow") = []
{
    for (auto x = -155.f; x < 156.f; x += 3.1f)
    {
        for (auto z = -96.f; z < 0.f; z += 3.1f)
            check(roofAt(x, z) < 19.5f);

        for (auto z = 0.f; z < 44.f; z += 3.1f)
            check(roofAt(x, z) < 21.5f);
    }

    check(museum().tiers.size() == 1);
    check(isNear(museum().tiers[0].top, 12.74, 0.001));
};

auto tPyramid = test("Metropolitan/theLehmanWingHasAPyramidOnItsTerrace") = []
{
    constexpr auto middle = PointXZ {-0.8f, -68.65f};
    constexpr auto radius = 11.54f;
    constexpr auto terrace = 13.375f;
    constexpr auto apex = 18.84f;

    check(isNear(roofAt(middle.x + 0.02f, middle.z + 0.01f), apex, 0.2));

    for (auto across: {-1.f, 1.f})
        for (auto along: {-1.f, 1.f})
        {
            auto roofOut = [&](float share)
            {
                auto offset = radius * share * 0.5f;
                return roofAt(middle.x + across * offset, middle.z + along * offset);
            };

            check(isNear(roofOut(0.5f), (apex + terrace) * 0.5f, 0.02));
            check(isNear(roofOut(1.1f), terrace, 0.01));
        }
};

auto tDendur = test("Metropolitan/dendursGlassLeansBackFromItsFootToTheRoof") = []
{
    constexpr auto floor = 3.656f;
    constexpr auto ceiling = 17.768f;

    for (auto z: {-9.f, 10.f, 31.f, 48.f})
    {
        for (auto height: {5.f, 9.f, 13.f, 17.f})
        {
            auto share = (height - floor) / (ceiling - floor);
            auto glass = std::lerp(146.913f, 142.416f, share);
            check(isNear(uptownSideAt(z, height), glass, 0.02));
        }

        check(isNear(uptownSideAt(z, 1.f), 147.25, 0.15));
    }

    for (auto ridge = 0; ridge < 6; ++ridge)
    {
        auto z = -5.828f + 10.002f * (float) ridge;
        check(isNear(roofAt(118.f, z + 0.01f), 19.44, 0.02));
        check(roofAt(118.f, z + 4.7f) < 18.45f);
    }
};

auto tAmericanWing = test("Metropolitan/theAmericanWingHasGlassTowardsThePark") = []
{
    for (auto x: {93.f, 114.f, 136.f})
        for (auto height: {1.1f, 7.f, 12.f})
            check(isNear(parkSideAt(x, height), -76.25, 0.01));

    check(parkSideAt(90.f, 7.f) > -76.f);
    check(parkSideAt(138.f, 7.f) > -76.f);
};

auto tRearWalls = test("Metropolitan/walkersMeetTheRearWhereItsWallsAre") = []
{
    auto& drawn = museum().tiers[0].outline;
    auto& walked = museum().streetWalls[0];
    auto numBesideDendur = 0;

    for (auto corner: walked)
    {
        auto isDrawn = std::ranges::any_of(
            drawn,
            [&](auto& other) { return corner.x == other.x && corner.z == other.z; });

        if (!isDrawn)
        {
            ++numBesideDendur;
            check(corner.z > 49.f);
        }
    }

    check(numBesideDendur == 1);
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

auto tClosed = test("Metropolitan/everySolidIsClosedAndFacesOutwards") = []
{
    for (auto& solid: museum().solids)
        checkClosed(solid, {});

    for (auto& group: museum().solidGroups)
        for (auto& place: group.places)
            for (auto& solid: group.solids)
                checkClosed(solid, place);
};

auto tGround = test("Metropolitan/itsWallsReachTheGround") = []
{
    constexpr auto wallsStart = -0.6f;

    for (auto& ring: museum().streetWalls)
        for (auto corner: ring)
        {
            auto ground = terrain().heightAt(museum().frame.toWorld(corner));
            check(ground - baseHeight() > wallsStart + 0.3f);
        }

    for (auto x = -151.f; x < 151.5f; x += 0.7f)
        check(frontAt(x, 0.01f) > 82.8f);
};

auto tReplaced = test("Metropolitan/replacesTheOldBlockAndItsWindows") = []
{
    auto colours = City::BuildingColours::embedded();
    auto tile = World::TileArchive::embedded().load(museumTile);
    auto whole = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(std::ranges::count_if(tile.buildings, isMuseum) == 1);
    tile.buildings.eraseIf(isMuseum);
    auto others = City::meshesOf({tile, {}, {}}, terrain(), colours);

    check(whole.walls.buildings.size()
          == others.walls.buildings.size() + museum().tiers.size());

    auto numTriangles =
        (whole.groundAndRoofs.indices.size() - others.groundAndRoofs.indices.size()
         + whole.walls.indices.size() - others.walls.indices.size())
        / 3;
    check(numTriangles > solids().indices.size() / 3);
    check(numTriangles < 20000);

    for (auto& tier: museum().tiers)
    {
        check(tier.faces.size() == tier.outline.size());
        check(Shapes::twiceSignedArea(tier.outline) < 0.0);

        for (auto& face: tier.faces)
            check(face.frontage == Shapes::Frontage::partyWall);
    }
};

// Walks along the museum's own axes for longer than it takes to reach a wall.
PointXZ endOfWalk(PointXZ start, double yaw)
{
    constexpr auto frame = 1.0 / 60.0;
    constexpr auto numFrames = 900;

    static const auto world = []
    {
        auto tiles = eacp::Vector<World::Tile> {};

        for (auto i = -2; i <= 2; ++i)
            for (auto j = -2; j <= 2; ++j)
            {
                auto key = World::TileKey {museumTile.i + i, museumTile.j + j};
                auto& tile = tiles.create();
                tile = World::TileArchive::embedded().load(key);
                tile.buildings.eraseIf([](auto& building)
                                       { return !isMuseum(building); });
                Landmarks::openStreetLevel(tile.buildings);
            }

        return Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                         Movement::Footprints {tiles},
                                         World::Terrain::embedded()};
    }();

    auto [x, z] = museum().frame.toWorld(start);
    auto walker = Movement::Walker {world, {x, z}};

    for (auto index = 0; index < numFrames; ++index)
        walker.update(
            world, {.forward = 1.0, .yaw = yaw - museum().frame.turn}, frame);

    auto position = walker.getPosition();
    return localOf({(float) position.x, (float) position.z});
}

auto tSolid = test("Metropolitan/aWalkerIsStoppedByItsWallsAndSteps") = []
{
    constexpr auto towardsPark = 0.0;
    constexpr auto towardsFifth = std::numbers::pi;
    constexpr auto uptown = std::numbers::pi * 0.5;
    constexpr auto clearance = (float) Movement::CollisionWorld::wallClearance;
    constexpr auto nearly = 0.05f;

    auto isStoppedAt = [&](float x, float wall)
    {
        auto end = endOfWalk({x, 112.f}, towardsPark);
        return isNear(end.z, wall + clearance, nearly);
    };

    for (auto x: {-20.f, -8.9f, 0.f, 17.8f})
        check(isStoppedAt(x, 103.06f));

    for (auto side: {-1.f, 1.f})
    {
        check(isStoppedAt(side * 26.8f, 90.79f));
        check(isStoppedAt(side * 37.7f, 107.635f));
        check(isStoppedAt(side * 65.f, 85.985f));
        check(isStoppedAt(side * 86.f, 83.15f));
        check(isStoppedAt(side * 120.f, 94.58f));
    }

    auto fromThePark = endOfWalk({0.f, -104.f}, towardsFifth);
    check(isNear(fromThePark.z, -95.1f - clearance, nearly));

    auto from80thStreet = endOfWalk({-162.f, 70.f}, uptown);
    check(isNear(from80thStreet.x, -152.47f - clearance, nearly));
};
} // namespace MetropolitanTests
